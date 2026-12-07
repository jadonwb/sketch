#include "backend.h"

#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEventLoopLocker>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>
#include <QTransform>
#include <QtMath>

#include "filepicker.h"
#include "portalfilepicker.h"

namespace {
constexpr qreal kSizePresets[5] = {1.5, 3.0, 6.0, 12.0, 22.0};

struct AspectPreset {
    const char *label;
    int width;
    int height;
};

constexpr AspectPreset kAspectPresets[5] = {
    {"16:10", 1600, 1000},
    {"16:9", 1600, 900},
    {"4:3", 1600, 1200},
    {"3:2", 1500, 1000},
    {"1:1", 1200, 1200},
};

const QStringList &defaultPalette() {
    static const QStringList colors = {
        QStringLiteral("#18181b"), // Ink black
        QStringLiteral("#dc2626"), // Red
        QStringLiteral("#2563eb"), // Blue
        QStringLiteral("#16a34a"), // Green
        QStringLiteral("#d97706"), // Amber
        QStringLiteral("#9333ea"), // Purple
        QStringLiteral("#f8fafc"), // Chalk white
    };
    return colors;
}

quint64 mixHash(quint64 seed, quint64 value) {
    seed ^= value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2);
    return seed;
}
} // namespace

Backend::Backend(FilePicker *picker, QObject *parent)
    : QObject(parent),
      m_picker(picker ? picker : new PortalFilePicker(this)),
      m_statusTimer(new QTimer(this)) {
    m_statusTimer->setSingleShot(true);
    m_statusTimer->setInterval(2600);
    connect(m_statusTimer, &QTimer::timeout, this, [this] {
        if (!m_statusText.isEmpty()) {
            m_statusText.clear();
            emit statusChanged();
        }
    });

    connect(m_picker, &FilePicker::openSelected, this, [this](const QUrl &url) {
        if (url.isLocalFile())
            openFile(url.toLocalFile());
    });
    connect(m_picker, &FilePicker::saveSelected, this, [this](const QUrl &url) {
        if (url.isLocalFile())
            saveToPath(url.toLocalFile());
    });
    connect(m_picker, &FilePicker::failed, this, [this](const QString &msg) {
        setError(msg);
    });

    m_savedSignature = currentContentSignature();
}

Backend::~Backend() {
    cancelPdfProcess();
}

void Backend::setTool(int tool) {
    const int clamped = qBound(static_cast<int>(Pen), tool, static_cast<int>(Eraser));
    if (m_tool == clamped)
        return;
    m_tool = clamped;
    emit toolChanged();
}

void Backend::setColorIndex(int index) {
    const int count = defaultPalette().size();
    const int clamped = qBound(0, index, count - 1);
    m_userPickedColor = true;
    if (m_colorIndex == clamped && !m_usingCustomColor)
        return;
    m_colorIndex = clamped;
    m_usingCustomColor = false;
    emit colorChanged();
}

void Backend::setCustomColor(const QColor &color) {
    if (!color.isValid())
        return;
    m_userPickedColor = true;
    m_customColor = color;
    m_usingCustomColor = true;
    emit colorChanged();
}

QStringList Backend::palette() const {
    return defaultPalette();
}

QColor Backend::activeColor() const {
    if (m_usingCustomColor)
        return m_customColor;
    return QColor(defaultPalette().at(m_colorIndex));
}

void Backend::setSizeIndex(int index) {
    const int clamped = qBound(0, index, 4);
    if (m_sizeIndex == clamped)
        return;
    m_sizeIndex = clamped;
    emit sizeChanged();
}

qreal Backend::currentStrokeWidth() const {
    return kSizePresets[m_sizeIndex];
}

void Backend::setBackgroundMode(int mode) {
    const int clamped = qBound(static_cast<int>(Paper), mode, static_cast<int>(Dark));
    if (m_backgroundMode == clamped)
        return;
    m_backgroundMode = clamped;

    // Flip default ink between black and white on blank canvases if the user hasn't picked a color.
    if (!m_userPickedColor && !hasDocument()) {
        const int target = (m_backgroundMode == Dark) ? defaultPalette().size() - 1 : 0;
        if (m_colorIndex != target) {
            m_colorIndex = target;
            emit colorChanged();
        }
    }

    invalidateBackground();
    emit backgroundChanged();
    emit repaintRequested();
}

bool Backend::canUndo() const {
    return !m_pages.value(m_currentPage).strokes.isEmpty();
}

bool Backend::canRedo() const {
    return !m_pages.value(m_currentPage).redoStack.isEmpty();
}

int Backend::strokeCount() const {
    return m_pages.value(m_currentPage).strokes.size();
}

bool Backend::unsaved() const {
    return currentContentSignature() != m_savedSignature;
}

quint64 Backend::currentContentSignature() const {
    quint64 h = 0;
    QList<int> pageKeys = m_pages.keys();
    std::sort(pageKeys.begin(), pageKeys.end());
    for (int page : pageKeys) {
        const auto &strokes = m_pages.value(page).strokes;
        if (strokes.isEmpty())
            continue;
        h = mixHash(h, static_cast<quint64>(page));
        for (const Stroke &s : strokes)
            h = mixHash(h, s.revision);
    }
    return h;
}

void Backend::markRevisionChanged() {
    emit historyChanged();
    emit unsavedChanged();
    emit repaintRequested();
}

void Backend::beginStroke(const QPointF &pos, qreal pressure, bool forceEraser) {
    clearError();
    m_drawing = true;
    m_activeStroke = Stroke{};
    m_activeStroke.tool = forceEraser ? Eraser : m_tool;
    m_activeStroke.color = activeColor();
    m_activeStroke.baseWidth = currentStrokeWidth();
    m_activeStroke.revision = m_nextRevision++;
    m_activeStroke.points.append({pos, qBound<qreal>(0.08, pressure, 1.0)});
    emit repaintRequested();
}

void Backend::extendStroke(const QPointF &pos, qreal pressure) {
    if (!m_drawing)
        return;
    const qreal clampedP = qBound<qreal>(0.08, pressure, 1.0);
    if (m_activeStroke.tool == Arrow || m_activeStroke.tool == Rect) {
        if (m_activeStroke.points.size() == 1)
            m_activeStroke.points.append({pos, clampedP});
        else
            m_activeStroke.points.last() = {pos, clampedP};
    } else {
        const QPointF last = m_activeStroke.points.last().pos;
        if (QLineF(last, pos).length() < 0.75)
            return;
        m_activeStroke.points.append({pos, clampedP});
    }
    emit repaintRequested();
}

void Backend::endStroke() {
    if (!m_drawing)
        return;
    m_drawing = false;
    PageHistory &hist = m_pages[m_currentPage];
    hist.strokes.append(m_activeStroke);
    hist.redoStack.clear();
    if (!m_inkDirty && m_cachedInk.size() == m_canvasSize) {
        QPainter ink(&m_cachedInk);
        ink.setClipRect(QRect(QPoint(0, 0), m_canvasSize));
        drawStroke(ink, m_activeStroke);
        m_sheetDirty = true;
    } else {
        invalidateInk();
    }
    m_activeStroke = Stroke{};
    markRevisionChanged();
}

QRectF Backend::fitRect(const QSizeF &viewport) const {
    if (viewport.width() <= 0 || viewport.height() <= 0 || m_canvasSize.isEmpty())
        return QRectF();
    constexpr qreal margin = 18.0;
    const qreal availW = qMax<qreal>(1.0, viewport.width() - margin * 2.0);
    const qreal availH = qMax<qreal>(1.0, viewport.height() - margin * 2.0);
    const qreal scale = qMin(availW / m_canvasSize.width(), availH / m_canvasSize.height());
    const qreal drawW = m_canvasSize.width() * scale;
    const qreal drawH = m_canvasSize.height() * scale;
    const qreal x = (viewport.width() - drawW) * 0.5;
    const qreal y = (viewport.height() - drawH) * 0.5;
    return QRectF(x, y, drawW, drawH);
}

QColor Backend::backgroundFillColor() const {
    if (m_backgroundMode == Dark)
        return QColor(QStringLiteral("#14151a"));
    return QColor(QStringLiteral("#fdfcf8"));
}

void Backend::drawStroke(QPainter &painter, const Stroke &stroke) const {
    if (stroke.points.isEmpty())
        return;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);

    if (stroke.tool == Eraser) {
        painter.setCompositionMode(QPainter::CompositionMode_Clear);
        QPen pen(Qt::transparent, stroke.baseWidth * 3.0, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(pen);
        if (stroke.points.size() == 1) {
            painter.drawPoint(stroke.points.first().pos);
        } else {
            QPainterPath path(stroke.points.first().pos);
            for (int i = 1; i < stroke.points.size(); ++i)
                path.lineTo(stroke.points[i].pos);
            painter.drawPath(path);
        }
        painter.restore();
        return;
    }

    if (stroke.tool == Highlighter) {
        QColor hi = stroke.color;
        hi.setAlpha(92);
        QPen pen(hi, stroke.baseWidth * 3.2, Qt::SolidLine, Qt::FlatCap, Qt::RoundJoin);
        painter.setPen(pen);
        if (stroke.points.size() == 1) {
            painter.drawPoint(stroke.points.first().pos);
        } else {
            QPainterPath path(stroke.points.first().pos);
            for (int i = 1; i < stroke.points.size(); ++i)
                path.lineTo(stroke.points[i].pos);
            painter.drawPath(path);
        }
        painter.restore();
        return;
    }

    if (stroke.tool == Rect) {
        QPen pen(stroke.color, stroke.baseWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(pen);
        painter.setBrush(Qt::NoBrush);
        const QPointF p0 = stroke.points.first().pos;
        const QPointF p1 = stroke.points.last().pos;
        painter.drawRoundedRect(QRectF(p0, p1).normalized(), 4.0, 4.0);
        painter.restore();
        return;
    }

    if (stroke.tool == Arrow) {
        QPen pen(stroke.color, stroke.baseWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(pen);
        const QPointF p0 = stroke.points.first().pos;
        const QPointF p1 = stroke.points.last().pos;
        painter.drawLine(p0, p1);
        const QLineF line(p0, p1);
        if (line.length() > 4.0) {
            const qreal angle = std::atan2(-line.dy(), line.dx());
            const qreal headLen = qMax<qreal>(14.0, stroke.baseWidth * 3.2);
            const qreal spread = M_PI / 6.5;
            const QPointF left = p1 - QPointF(std::cos(angle - spread) * headLen, -std::sin(angle - spread) * headLen);
            const QPointF right = p1 - QPointF(std::cos(angle + spread) * headLen, -std::sin(angle + spread) * headLen);
            painter.drawLine(p1, left);
            painter.drawLine(p1, right);
        }
        painter.restore();
        return;
    }

    // Pen: pressure-sensitive segments for stylus input and crisp strokes for mouse.
    if (stroke.points.size() == 1) {
        const qreal w = stroke.baseWidth * (0.45 + 1.1 * stroke.points.first().pressure);
        painter.setPen(Qt::NoPen);
        painter.setBrush(stroke.color);
        painter.drawEllipse(stroke.points.first().pos, w * 0.5, w * 0.5);
        painter.restore();
        return;
    }

    for (int i = 1; i < stroke.points.size(); ++i) {
        const StrokePoint &a = stroke.points[i - 1];
        const StrokePoint &b = stroke.points[i];
        const qreal avgP = (a.pressure + b.pressure) * 0.5;
        const qreal w = qMax<qreal>(1.0, stroke.baseWidth * (0.45 + 1.1 * avgP));
        QPen pen(stroke.color, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
        painter.setPen(pen);
        painter.drawLine(a.pos, b.pos);
    }
    painter.restore();
}

void Backend::invalidateBackground() {
    m_backgroundDirty = true;
    m_sheetDirty = true;
}

void Backend::invalidateInk() {
    m_inkDirty = true;
    m_sheetDirty = true;
}

void Backend::ensureBackgroundCache() const {
    if (!m_backgroundDirty && m_cachedBackground.size() == m_canvasSize)
        return;
    m_cachedBackground = QImage(m_canvasSize, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&m_cachedBackground);
    p.setClipRect(QRect(QPoint(0, 0), m_canvasSize));
    p.fillRect(QRect(QPoint(0, 0), m_canvasSize), backgroundFillColor());

    if (!m_backgroundImage.isNull()) {
        p.setRenderHint(QPainter::SmoothPixmapTransform, true);
        p.drawImage(QRect(QPoint(0, 0), m_canvasSize), m_backgroundImage);
    } else if (m_backgroundMode == Grid) {
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(QStringLiteral("#cbd5e1")));
        constexpr int step = 32;
        for (int y = step; y < m_canvasSize.height(); y += step) {
            for (int x = step; x < m_canvasSize.width(); x += step)
                p.drawEllipse(QPointF(x, y), 1.4, 1.4);
        }
    }
    m_backgroundDirty = false;
    m_sheetDirty = true;
}

void Backend::ensureInkCache() const {
    if (!m_inkDirty && m_cachedInk.size() == m_canvasSize)
        return;
    m_cachedInk = QImage(m_canvasSize, QImage::Format_ARGB32_Premultiplied);
    m_cachedInk.fill(Qt::transparent);
    QPainter ink(&m_cachedInk);
    ink.setClipRect(QRect(QPoint(0, 0), m_canvasSize));
    const auto &strokes = m_pages.value(m_currentPage).strokes;
    for (const Stroke &s : strokes)
        drawStroke(ink, s);
    m_inkDirty = false;
    m_sheetDirty = true;
}

void Backend::ensureSheetCache() const {
    ensureBackgroundCache();
    ensureInkCache();
    if (!m_sheetDirty && m_cachedSheet.size() == m_canvasSize)
        return;
    m_cachedSheet = m_cachedBackground;
    QPainter p(&m_cachedSheet);
    p.drawImage(0, 0, m_cachedInk);
    m_sheetDirty = false;
}

void Backend::paintContent(QPainter &painter, const QSize &size) const {
    painter.save();
    painter.setClipRect(QRect(QPoint(0, 0), size));
    if (size == m_canvasSize) {
        ensureBackgroundCache();
        ensureInkCache();
        painter.drawImage(0, 0, m_cachedBackground);
        if (m_drawing && m_activeStroke.tool == Eraser) {
            m_eraserScratch = m_cachedInk;
            QPainter ink(&m_eraserScratch);
            ink.setClipRect(QRect(QPoint(0, 0), size));
            drawStroke(ink, m_activeStroke);
            painter.drawImage(0, 0, m_eraserScratch);
        } else {
            painter.drawImage(0, 0, m_cachedInk);
            if (m_drawing)
                drawStroke(painter, m_activeStroke);
        }
        painter.restore();
        return;
    }

    painter.fillRect(QRect(QPoint(0, 0), size), backgroundFillColor());
    if (!m_backgroundImage.isNull()) {
        painter.setRenderHint(QPainter::SmoothPixmapTransform, true);
        painter.drawImage(QRect(QPoint(0, 0), size), m_backgroundImage);
    }
    QImage inkLayer(size, QImage::Format_ARGB32_Premultiplied);
    inkLayer.fill(Qt::transparent);
    {
        QPainter ink(&inkLayer);
        ink.setClipRect(QRect(QPoint(0, 0), size));
        const auto &strokes = m_pages.value(m_currentPage).strokes;
        for (const Stroke &s : strokes)
            drawStroke(ink, s);
        if (m_drawing)
            drawStroke(ink, m_activeStroke);
    }
    painter.drawImage(0, 0, inkLayer);
    painter.restore();
}

void Backend::paintCanvas(QPainter &painter, const QSizeF &viewport) const {
    const QRectF target = fitRect(viewport);
    if (target.isEmpty())
        return;

    painter.save();
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    // Subtle drop shadow around the canvas sheet.
    painter.setPen(Qt::NoPen);
    painter.setBrush(QColor(0, 0, 0, 55));
    painter.drawRoundedRect(target.adjusted(2, 4, 2, 4), 4, 4);

    if (m_drawing && m_activeStroke.tool == Eraser) {
        ensureBackgroundCache();
        ensureInkCache();
        m_eraserScratch = m_cachedInk;
        {
            QPainter ink(&m_eraserScratch);
            ink.setClipRect(QRect(QPoint(0, 0), m_canvasSize));
            drawStroke(ink, m_activeStroke);
        }
        painter.drawImage(target, m_cachedBackground);
        painter.drawImage(target, m_eraserScratch);
    } else {
        ensureSheetCache();
        painter.drawImage(target, m_cachedSheet);
        if (m_drawing) {
            painter.setClipRect(target);
            painter.translate(target.topLeft());
            painter.scale(target.width() / m_canvasSize.width(), target.height() / m_canvasSize.height());
            drawStroke(painter, m_activeStroke);
        }
    }
    painter.restore();
}

QImage Backend::renderExportImage() const {
    if (!m_drawing) {
        ensureSheetCache();
        return m_cachedSheet.copy();
    }
    QImage out(m_canvasSize, QImage::Format_ARGB32_Premultiplied);
    QPainter p(&out);
    paintContent(p, m_canvasSize);
    return out;
}

void Backend::openFileDialog() {
    clearError();
    m_picker->openDocument();
}

void Backend::saveFileDialog() {
    clearError();
    const QString pics = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    const QString dir = QDir(pics).exists() ? pics : QDir::homePath();
    const QString stamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    const QString base = m_documentName.isEmpty() ? QStringLiteral("sketch-%1.png").arg(stamp)
                                                  : QFileInfo(m_documentName).completeBaseName() + QStringLiteral("-annotated.png");
    m_picker->saveImage(QUrl::fromLocalFile(QDir(dir).filePath(base)));
}

bool Backend::openFile(const QString &path) {
    clearError();
    const QFileInfo info(path);
    if (!info.exists() || !info.isFile()) {
        setError(tr("File not found: %1").arg(path));
        return false;
    }

    if (info.suffix().compare(QStringLiteral("pdf"), Qt::CaseInsensitive) == 0) {
        loadPdf(info.absoluteFilePath());
        return true;
    }

    QImageReader reader(info.absoluteFilePath());
    reader.setAutoTransform(true);
    const QImage img = reader.read();
    if (img.isNull()) {
        setError(tr("Could not open image: %1").arg(reader.errorString()));
        return false;
    }

    cancelPdfProcess();
    m_pdfCache.clear();
    m_pages.clear();
    m_documentPath = info.absoluteFilePath();
    m_documentName = info.fileName();
    m_isPdf = false;
    m_currentPage = 1;
    m_pageCount = 1;
    m_rotationSteps = 0;
    m_backgroundImage = img;
    m_canvasSize = img.size();
    m_portrait = m_canvasSize.height() > m_canvasSize.width();
    m_savedSignature = currentContentSignature();
    invalidateBackground();
    invalidateInk();

    emit documentChanged();
    emit canvasChanged();
    emit historyChanged();
    emit unsavedChanged();
    emit repaintRequested();
    setStatus(tr("Opened %1").arg(m_documentName));
    return true;
}

void Backend::cancelPdfProcess() {
    if (!m_pdfProcess)
        return;
    m_pdfProcess->disconnect(this);
    m_pdfProcess->kill();
    m_pdfProcess->deleteLater();
    m_pdfProcess = nullptr;
    if (m_loading) {
        m_loading = false;
        emit loadingChanged();
    }
}

void Backend::loadPdf(const QString &path) {
    cancelPdfProcess();
    if (QStandardPaths::findExecutable(QStringLiteral("pdftoppm")).isEmpty()) {
        setError(tr("PDF annotation requires poppler (pdftoppm)."));
        return;
    }

    int pages = 1;
    if (!QStandardPaths::findExecutable(QStringLiteral("pdfinfo")).isEmpty()) {
        QProcess infoProc;
        infoProc.start(QStringLiteral("pdfinfo"), {path});
        if (infoProc.waitForFinished(3000) && infoProc.exitCode() == 0) {
            const QString out = QString::fromUtf8(infoProc.readAllStandardOutput());
            const QRegularExpression re(QStringLiteral("Pages:\\s+(\\d+)"));
            const auto match = re.match(out);
            if (match.hasMatch())
                pages = qMax(1, match.captured(1).toInt());
        }
    }

    m_pdfCache.clear();
    m_pages.clear();
    m_documentPath = path;
    m_documentName = QFileInfo(path).fileName();
    m_isPdf = true;
    m_currentPage = 1;
    m_pageCount = pages;
    m_rotationSteps = 0;
    m_savedSignature = currentContentSignature();
    emit documentChanged();
    emit historyChanged();
    emit unsavedChanged();

    renderPdfPage(1);
}

void Backend::renderPdfPage(int page) {
    if (!m_isPdf || m_documentPath.isEmpty())
        return;
    const int clamped = qBound(1, page, m_pageCount);
    m_currentPage = clamped;
    emit documentChanged();
    emit historyChanged();

    if (m_pdfCache.contains(clamped)) {
        QImage img = m_pdfCache.value(clamped);
        if (m_rotationSteps != 0)
            img = img.transformed(QTransform().rotate(90 * m_rotationSteps), Qt::SmoothTransformation);
        m_backgroundImage = img;
        m_canvasSize = m_backgroundImage.size();
        m_portrait = m_canvasSize.height() > m_canvasSize.width();
        invalidateBackground();
        invalidateInk();
        emit canvasChanged();
        emit repaintRequested();
        return;
    }

    cancelPdfProcess();
    m_loading = true;
    emit loadingChanged();

    auto *locker = new QEventLoopLocker();
    auto *proc = new QProcess(this);
    m_pdfProcess = proc;
    const QString prefix = m_pdfTempDir.filePath(QStringLiteral("page-%1").arg(clamped));
    const QStringList args = {
        QStringLiteral("-png"),
        QStringLiteral("-r"), QStringLiteral("150"),
        QStringLiteral("-f"), QString::number(clamped),
        QStringLiteral("-l"), QString::number(clamped),
        QStringLiteral("-singlefile"),
        m_documentPath,
        prefix,
    };

    connect(proc, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
            [this, proc, locker, clamped, prefix](int exitCode, QProcess::ExitStatus status) {
                delete locker;
                if (m_pdfProcess == proc)
                    m_pdfProcess = nullptr;
                proc->deleteLater();
                m_loading = false;
                emit loadingChanged();

                if (status != QProcess::NormalExit || exitCode != 0) {
                    setError(tr("Failed to render PDF page %1.").arg(clamped));
                    return;
                }
                const QImage img(prefix + QStringLiteral(".png"));
                if (img.isNull()) {
                    setError(tr("Failed to load rendered PDF page %1.").arg(clamped));
                    return;
                }
                m_pdfCache.insert(clamped, img);
                if (m_currentPage == clamped) {
                    QImage display = img;
                    if (m_rotationSteps != 0)
                        display = display.transformed(QTransform().rotate(90 * m_rotationSteps), Qt::SmoothTransformation);
                    m_backgroundImage = display;
                    m_canvasSize = display.size();
                    m_portrait = m_canvasSize.height() > m_canvasSize.width();
                    invalidateBackground();
                    invalidateInk();
                    emit canvasChanged();
                    emit repaintRequested();
                    setStatus(tr("Page %1 of %2").arg(m_currentPage).arg(m_pageCount));
                }
            });

    proc->start(QStringLiteral("pdftoppm"), args);
}

bool Backend::pasteImage() {
    clearError();
    QClipboard *clip = QGuiApplication::clipboard();
    if (!clip) {
        setError(tr("Clipboard is not available."));
        return false;
    }
    const QImage img = clip->image();
    if (img.isNull()) {
        setError(tr("No image in clipboard."));
        return false;
    }

    cancelPdfProcess();
    m_pdfCache.clear();
    m_pages.clear();
    m_documentPath.clear();
    m_documentName = tr("Clipboard image");
    m_isPdf = false;
    m_currentPage = 1;
    m_pageCount = 1;
    m_rotationSteps = 0;
    m_backgroundImage = img;
    m_canvasSize = img.size();
    m_portrait = m_canvasSize.height() > m_canvasSize.width();
    m_savedSignature = currentContentSignature();
    invalidateBackground();
    invalidateInk();

    emit documentChanged();
    emit canvasChanged();
    emit historyChanged();
    emit unsavedChanged();
    emit repaintRequested();
    setStatus(tr("Pasted image from clipboard"));
    return true;
}

void Backend::newBlank() {
    clearError();
    cancelPdfProcess();
    m_pdfCache.clear();
    m_pages.clear();
    m_documentPath.clear();
    m_documentName.clear();
    m_isPdf = false;
    m_currentPage = 1;
    m_pageCount = 1;
    m_rotationSteps = 0;
    m_backgroundImage = QImage();
    const AspectPreset &preset = kAspectPresets[m_aspectIndex];
    m_canvasSize = QSize(preset.width, preset.height);
    m_portrait = false;
    m_savedSignature = currentContentSignature();
    invalidateBackground();
    invalidateInk();

    emit documentChanged();
    emit canvasChanged();
    emit historyChanged();
    emit unsavedChanged();
    emit repaintRequested();
    setStatus(tr("New blank canvas"));
}

void Backend::toggleOrientation() {
    clearError();
    const qreal oldH = m_canvasSize.height();
    m_canvasSize.transpose();
    m_portrait = (m_canvasSize.width() == m_canvasSize.height())
        ? !m_portrait
        : (m_canvasSize.height() > m_canvasSize.width());
    m_rotationSteps = (m_rotationSteps + 1) % 4;

    if (!m_backgroundImage.isNull())
        m_backgroundImage = m_backgroundImage.transformed(QTransform().rotate(90), Qt::SmoothTransformation);

    // Rotate existing strokes 90 degrees clockwise so annotations stay aligned with the sheet.
    auto rotateStroke = [oldH](Stroke &s) {
        for (StrokePoint &pt : s.points)
            pt.pos = QPointF(oldH - pt.pos.y(), pt.pos.x());
    };
    for (auto it = m_pages.begin(); it != m_pages.end(); ++it) {
        for (Stroke &s : it->strokes)
            rotateStroke(s);
        for (Stroke &s : it->redoStack)
            rotateStroke(s);
    }

    invalidateBackground();
    invalidateInk();
    emit canvasChanged();
    emit repaintRequested();
    setStatus(portrait() ? tr("Portrait orientation") : tr("Landscape orientation"));
}

QString Backend::aspectLabel() const {
    return QString::fromLatin1(kAspectPresets[m_aspectIndex].label);
}

void Backend::cycleAspectRatio() {
    if (hasDocument())
        return;
    clearError();
    const QSize oldSize = m_canvasSize;
    m_aspectIndex = (m_aspectIndex + 1) % 5;
    const AspectPreset &preset = kAspectPresets[m_aspectIndex];
    QSize nextSize(preset.width, preset.height);
    if (m_portrait && nextSize.width() != nextSize.height())
        nextSize.transpose();
    m_canvasSize = nextSize;

    const QPointF delta((nextSize.width() - oldSize.width()) * 0.5,
                        (nextSize.height() - oldSize.height()) * 0.5);
    if (!delta.isNull()) {
        for (auto it = m_pages.begin(); it != m_pages.end(); ++it) {
            for (Stroke &s : it->strokes)
                for (StrokePoint &pt : s.points)
                    pt.pos += delta;
            for (Stroke &s : it->redoStack)
                for (StrokePoint &pt : s.points)
                    pt.pos += delta;
        }
    }

    invalidateBackground();
    invalidateInk();
    emit canvasChanged();
    emit repaintRequested();
    setStatus(tr("Aspect ratio %1").arg(aspectLabel()));
}

void Backend::smallerStroke() {
    setSizeIndex(m_sizeIndex - 1);
}

void Backend::largerStroke() {
    setSizeIndex(m_sizeIndex + 1);
}

void Backend::cycleBackground() {
    if (hasDocument())
        return;
    setBackgroundMode((m_backgroundMode + 1) % 3);
}

void Backend::undo() {
    PageHistory &hist = m_pages[m_currentPage];
    if (hist.strokes.isEmpty())
        return;
    hist.redoStack.append(hist.strokes.takeLast());
    invalidateInk();
    markRevisionChanged();
}

void Backend::redo() {
    PageHistory &hist = m_pages[m_currentPage];
    if (hist.redoStack.isEmpty())
        return;
    hist.strokes.append(hist.redoStack.takeLast());
    invalidateInk();
    markRevisionChanged();
}

void Backend::clearPage() {
    PageHistory &hist = m_pages[m_currentPage];
    if (hist.strokes.isEmpty())
        return;
    hist.strokes.clear();
    hist.redoStack.clear();
    invalidateInk();
    markRevisionChanged();
}

void Backend::nextPage() {
    if (m_isPdf && m_currentPage < m_pageCount)
        renderPdfPage(m_currentPage + 1);
}

void Backend::prevPage() {
    if (m_isPdf && m_currentPage > 1)
        renderPdfPage(m_currentPage - 1);
}

bool Backend::copyToClipboard() {
    clearError();
    QClipboard *clip = QGuiApplication::clipboard();
    if (!clip) {
        setError(tr("Clipboard is not available."));
        return false;
    }
    clip->setImage(renderExportImage());
    m_savedSignature = currentContentSignature();
    emit unsavedChanged();
    setStatus(tr("Copied PNG to clipboard"));
    return true;
}

bool Backend::saveToPath(const QString &path) {
    clearError();
    QString outPath = path;
    if (!outPath.endsWith(QStringLiteral(".png"), Qt::CaseInsensitive))
        outPath += QStringLiteral(".png");

    QSaveFile file(outPath);
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly)) {
        setError(tr("Could not save PNG: %1").arg(file.errorString()));
        return false;
    }

    const QImage image = renderExportImage();
    if (!image.save(&file, "PNG") || !file.commit()) {
        setError(tr("Could not save PNG: %1").arg(file.errorString()));
        return false;
    }

    m_savedSignature = currentContentSignature();
    emit unsavedChanged();
    setStatus(tr("Saved %1").arg(QFileInfo(outPath).fileName()));
    return true;
}

void Backend::clearError() {
    if (m_errorText.isEmpty())
        return;
    m_errorText.clear();
    emit errorChanged();
}

void Backend::setStatus(const QString &text) {
    m_statusText = text;
    emit statusChanged();
    m_statusTimer->start();
}

void Backend::setError(const QString &text) {
    m_errorText = text;
    emit errorChanged();
}
