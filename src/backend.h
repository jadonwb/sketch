#pragma once

#include <QColor>
#include <QHash>
#include <QImage>
#include <QObject>
#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QStringList>
#include <QTemporaryDir>
#include <QUrl>
#include <QVector>

class FilePicker;
class QPainter;
class QProcess;
class QTimer;

struct StrokePoint {
    QPointF pos;
    qreal pressure = 0.5;
};

struct Stroke {
    int tool = 0; // 0=Pen, 1=Highlighter, 2=Arrow, 3=Rect, 4=Eraser
    QColor color;
    qreal baseWidth = 6.0;
    QVector<StrokePoint> points;
    quint64 revision = 0;
};

class Backend : public QObject {
    Q_OBJECT

    Q_PROPERTY(int tool READ tool WRITE setTool NOTIFY toolChanged)
    Q_PROPERTY(int colorIndex READ colorIndex WRITE setColorIndex NOTIFY colorChanged)
    Q_PROPERTY(bool usingCustomColor READ usingCustomColor NOTIFY colorChanged)
    Q_PROPERTY(QStringList palette READ palette CONSTANT)
    Q_PROPERTY(QColor activeColor READ activeColor NOTIFY colorChanged)
    Q_PROPERTY(int sizeIndex READ sizeIndex WRITE setSizeIndex NOTIFY sizeChanged)
    Q_PROPERTY(int backgroundMode READ backgroundMode WRITE setBackgroundMode NOTIFY backgroundChanged)

    Q_PROPERTY(bool hasDocument READ hasDocument NOTIFY documentChanged)
    Q_PROPERTY(bool isPdf READ isPdf NOTIFY documentChanged)
    Q_PROPERTY(QString documentName READ documentName NOTIFY documentChanged)
    Q_PROPERTY(int currentPage READ currentPage NOTIFY documentChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY documentChanged)
    Q_PROPERTY(int canvasWidth READ canvasWidth NOTIFY canvasChanged)
    Q_PROPERTY(int canvasHeight READ canvasHeight NOTIFY canvasChanged)
    Q_PROPERTY(bool portrait READ portrait NOTIFY canvasChanged)
    Q_PROPERTY(QString aspectLabel READ aspectLabel NOTIFY canvasChanged)
    Q_PROPERTY(bool loading READ loading NOTIFY loadingChanged)

    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(int strokeCount READ strokeCount NOTIFY historyChanged)
    Q_PROPERTY(bool unsaved READ unsaved NOTIFY unsavedChanged)

    Q_PROPERTY(QString statusText READ statusText NOTIFY statusChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY errorChanged)

public:
    enum Tool {
        Pen = 0,
        Highlighter = 1,
        Arrow = 2,
        Rect = 3,
        Eraser = 4
    };
    Q_ENUM(Tool)

    enum BackgroundMode {
        Paper = 0,
        Grid = 1,
        Dark = 2
    };
    Q_ENUM(BackgroundMode)

    explicit Backend(FilePicker *picker = nullptr, QObject *parent = nullptr);
    ~Backend() override;

    int tool() const { return m_tool; }
    void setTool(int tool);

    int colorIndex() const { return m_colorIndex; }
    void setColorIndex(int index);
    bool usingCustomColor() const { return m_usingCustomColor; }
    Q_INVOKABLE void setCustomColor(const QColor &color);
    QStringList palette() const;
    QColor activeColor() const;

    int sizeIndex() const { return m_sizeIndex; }
    void setSizeIndex(int index);
    qreal currentStrokeWidth() const;

    int backgroundMode() const { return m_backgroundMode; }
    void setBackgroundMode(int mode);

    bool hasDocument() const { return !m_documentPath.isEmpty() || !m_backgroundImage.isNull(); }
    bool isPdf() const { return m_isPdf; }
    QString documentName() const { return m_documentName; }
    int currentPage() const { return m_currentPage; }
    int pageCount() const { return m_pageCount; }
    int canvasWidth() const { return m_canvasSize.width(); }
    int canvasHeight() const { return m_canvasSize.height(); }
    bool portrait() const { return m_canvasSize.height() > m_canvasSize.width(); }
    QString aspectLabel() const;
    bool loading() const { return m_loading; }

    bool canUndo() const;
    bool canRedo() const;
    int strokeCount() const;
    bool unsaved() const;

    QString statusText() const { return m_statusText; }
    QString errorText() const { return m_errorText; }

    // Canvas interaction (in logical canvas coordinates).
    void beginStroke(const QPointF &pos, qreal pressure, bool forceEraser = false);
    void extendStroke(const QPointF &pos, qreal pressure);
    void endStroke();

    // Shared rendering used by both SketchCanvas and PNG exporter.
    QRectF fitRect(const QSizeF &viewport) const;
    void paintCanvas(QPainter &painter, const QSizeF &viewport) const;
    QImage renderExportImage() const;

    Q_INVOKABLE void openFileDialog();
    Q_INVOKABLE void saveFileDialog();
    Q_INVOKABLE bool openFile(const QString &path);
    Q_INVOKABLE bool pasteImage();
    Q_INVOKABLE void newBlank();
    Q_INVOKABLE void toggleOrientation();
    Q_INVOKABLE void cycleAspectRatio();
    Q_INVOKABLE void smallerStroke();
    Q_INVOKABLE void largerStroke();
    Q_INVOKABLE void cycleBackground();
    Q_INVOKABLE void undo();
    Q_INVOKABLE void redo();
    Q_INVOKABLE void clearPage();
    Q_INVOKABLE void nextPage();
    Q_INVOKABLE void prevPage();
    Q_INVOKABLE bool copyToClipboard();
    Q_INVOKABLE bool saveToPath(const QString &path);
    Q_INVOKABLE void clearError();

signals:
    void toolChanged();
    void colorChanged();
    void sizeChanged();
    void backgroundChanged();
    void documentChanged();
    void canvasChanged();
    void loadingChanged();
    void historyChanged();
    void unsavedChanged();
    void statusChanged();
    void errorChanged();
    void repaintRequested();

private:
    struct PageHistory {
        QVector<Stroke> strokes;
        QVector<Stroke> redoStack;
    };

    void ensureBackgroundCache() const;
    void ensureInkCache() const;
    void ensureSheetCache() const;
    void invalidateBackground();
    void invalidateInk();
    void paintContent(QPainter &painter, const QSize &size) const;
    void drawStroke(QPainter &painter, const Stroke &stroke) const;
    void loadPdf(const QString &path);
    void renderPdfPage(int page);
    void setStatus(const QString &text);
    void setError(const QString &text);
    void markRevisionChanged();
    quint64 currentContentSignature() const;
    QColor backgroundFillColor() const;
    void cancelPdfProcess();

    FilePicker *m_picker = nullptr;
    int m_tool = Pen;
    int m_colorIndex = 0;
    bool m_usingCustomColor = false;
    QColor m_customColor{QStringLiteral("#06b6d4")};
    bool m_userPickedColor = false;
    int m_sizeIndex = 2; // Default M (XS=0, S=1, M=2, L=3, XL=4)
    int m_backgroundMode = Paper;

    QString m_documentPath;
    QString m_documentName;
    bool m_isPdf = false;
    int m_currentPage = 1;
    int m_pageCount = 1;
    int m_rotationSteps = 0; // 0, 1, 2, 3 quarter-turns clockwise
    int m_aspectIndex = 0;   // 0=16:10, 1=16:9, 2=4:3, 3=3:2, 4=1:1
    QSize m_canvasSize{1600, 1000};
    QImage m_backgroundImage;
    QHash<int, QImage> m_pdfCache;
    QTemporaryDir m_pdfTempDir;
    QProcess *m_pdfProcess = nullptr;
    bool m_loading = false;

    QHash<int, PageHistory> m_pages;
    bool m_drawing = false;
    Stroke m_activeStroke;
    quint64 m_nextRevision = 1;
    quint64 m_savedSignature = 0;

    QString m_statusText;
    QString m_errorText;
    QTimer *m_statusTimer = nullptr;

    mutable QImage m_cachedBackground;
    mutable bool m_backgroundDirty = true;
    mutable QImage m_cachedInk;
    mutable bool m_inkDirty = true;
    mutable QImage m_cachedSheet;
    mutable bool m_sheetDirty = true;
    mutable QImage m_eraserScratch;
};
