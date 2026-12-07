#include "canvas.h"

#include <QHoverEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPointingDevice>
#include <QTabletEvent>

#include "backend.h"

SketchCanvas::SketchCanvas(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAcceptedMouseButtons(Qt::LeftButton);
    setAcceptHoverEvents(true);
    setAntialiasing(true);
    setOpaquePainting(false);
}

void SketchCanvas::setController(Backend *backend) {
    if (m_backend == backend)
        return;
    if (m_backend)
        disconnect(m_backend, nullptr, this, nullptr);
    m_backend = backend;
    if (m_backend) {
        connect(m_backend, &Backend::repaintRequested, this, [this] { update(); });
        connect(m_backend, &Backend::canvasChanged, this, [this] {
            emit hoverChanged();
            update();
        });
        connect(m_backend, &Backend::toolChanged, this, [this] { emit hoverChanged(); });
        connect(m_backend, &Backend::sizeChanged, this, [this] { emit hoverChanged(); });
    }
    emit controllerChanged();
    update();
}

bool SketchCanvas::mapToCanvas(const QPointF &viewPos, QPointF *canvasPos, bool requireInside) const {
    if (!m_backend)
        return false;
    const QRectF target = m_backend->fitRect(boundingRect().size());
    if (target.isEmpty())
        return false;
    if (requireInside && !target.contains(viewPos))
        return false;
    const qreal nx = (viewPos.x() - target.left()) / target.width();
    const qreal ny = (viewPos.y() - target.top()) / target.height();
    *canvasPos = QPointF(nx * m_backend->canvasWidth(), ny * m_backend->canvasHeight());
    return true;
}

bool SketchCanvas::isFreehandTool() const {
    if (!m_backend)
        return true;
    const int t = m_backend->tool();
    return t == Backend::Pen || t == Backend::Highlighter || t == Backend::Eraser;
}

void SketchCanvas::updateHover(const QPointF &viewPos, bool active) {
    if (m_hovering == active && m_hoverPos == viewPos)
        return;
    m_hoverPos = viewPos;
    m_hovering = active;
    emit hoverChanged();
}

bool SketchCanvas::hoverOnSheet() const {
    if (!m_hovering || !m_backend)
        return false;
    return m_backend->fitRect(boundingRect().size()).contains(m_hoverPos);
}

qreal SketchCanvas::hoverRadius() const {
    if (!m_backend)
        return 4.0;
    const QRectF target = m_backend->fitRect(boundingRect().size());
    if (target.isEmpty())
        return 4.0;
    const qreal scale = target.width() / qMax(1, m_backend->canvasWidth());
    qreal radius = qMax<qreal>(3.0, m_backend->currentStrokeWidth() * scale * 0.5);
    if (m_hoverEraser || m_backend->tool() == Backend::Eraser || m_backend->tool() == Backend::Highlighter)
        radius = qMax<qreal>(6.0, radius * 2.8);
    return radius;
}

void SketchCanvas::stylusPress(qreal x, qreal y, qreal pressure, bool isEraser) {
    if (!m_backend)
        return;
    const QPointF localPos(x, y);
    if (m_hoverEraser != isEraser) {
        m_hoverEraser = isEraser;
        emit hoverChanged();
    }
    updateHover(localPos, true);
    QPointF canvasPos;
    if (!mapToCanvas(localPos, &canvasPos, true))
        return;
    m_tabletActive = true;
    m_backend->beginStroke(canvasPos, pressure > 0.0 ? pressure : 0.5, isEraser);
}

void SketchCanvas::stylusMove(qreal x, qreal y, qreal pressure, bool isEraser) {
    if (!m_backend)
        return;
    const QPointF localPos(x, y);
    if (m_hoverEraser != isEraser) {
        m_hoverEraser = isEraser;
        emit hoverChanged();
    }
    updateHover(localPos, true);
    if (!m_tabletActive)
        return;
    QPointF canvasPos;
    const bool requireInside = isEraser || isFreehandTool();
    if (!mapToCanvas(localPos, &canvasPos, requireInside)) {
        m_backend->endStroke();
        m_tabletActive = false;
        return;
    }
    m_backend->extendStroke(canvasPos, pressure > 0.0 ? pressure : 0.5);
}

void SketchCanvas::stylusRelease() {
    if (!m_backend || !m_tabletActive)
        return;
    m_backend->endStroke();
    m_tabletActive = false;
}

void SketchCanvas::stylusHover(qreal x, qreal y, bool isEraser) {
    if (m_hoverEraser != isEraser) {
        m_hoverEraser = isEraser;
        emit hoverChanged();
    }
    updateHover(QPointF(x, y), true);
}

void SketchCanvas::stylusHoverLeave() {
    if (m_hoverEraser) {
        m_hoverEraser = false;
        emit hoverChanged();
    }
    updateHover(m_hoverPos, false);
}

bool SketchCanvas::event(QEvent *e) {
    if (e->type() == QEvent::TabletPress || e->type() == QEvent::TabletMove || e->type() == QEvent::TabletRelease) {
        auto *te = static_cast<QTabletEvent *>(e);
        const QPointF localPos = te->position();
        if (!m_backend)
            return QQuickPaintedItem::event(e);

        const bool isEraser = te->pointerType() == QPointingDevice::PointerType::Eraser;
        if (m_hoverEraser != isEraser) {
            m_hoverEraser = isEraser;
            emit hoverChanged();
        }
        updateHover(localPos, true);

        if (e->type() == QEvent::TabletPress) {
            QPointF canvasPos;
            if (!mapToCanvas(localPos, &canvasPos, true))
                return true;
            m_tabletActive = true;
            m_backend->beginStroke(canvasPos, te->pressure() > 0.0 ? te->pressure() : 0.5, isEraser);
            te->accept();
            return true;
        }
        if (e->type() == QEvent::TabletMove && m_tabletActive) {
            QPointF canvasPos;
            const bool requireInside = isEraser || isFreehandTool();
            if (!mapToCanvas(localPos, &canvasPos, requireInside)) {
                m_backend->endStroke();
                m_tabletActive = false;
                te->accept();
                return true;
            }
            m_backend->extendStroke(canvasPos, te->pressure() > 0.0 ? te->pressure() : 0.5);
            te->accept();
            return true;
        }
        if (e->type() == QEvent::TabletRelease && m_tabletActive) {
            m_backend->endStroke();
            m_tabletActive = false;
            te->accept();
            return true;
        }
    }
    return QQuickPaintedItem::event(e);
}

void SketchCanvas::mousePressEvent(QMouseEvent *event) {
    if (m_tabletActive || !m_backend || event->button() != Qt::LeftButton)
        return;
    QPointF canvasPos;
    if (!mapToCanvas(event->position(), &canvasPos, true))
        return;
    const bool devEraser = event->pointingDevice()
        && event->pointingDevice()->pointerType() == QPointingDevice::PointerType::Eraser;
    m_mouseEraser = m_hoverEraser || devEraser;
    m_mouseDrawing = true;
    updateHover(event->position(), true);
    m_backend->beginStroke(canvasPos, 0.55, m_mouseEraser);
    event->accept();
}

void SketchCanvas::mouseMoveEvent(QMouseEvent *event) {
    if (m_tabletActive || !m_backend || !m_mouseDrawing)
        return;
    QPointF canvasPos;
    if (!mapToCanvas(event->position(), &canvasPos, m_mouseEraser || isFreehandTool())) {
        m_mouseDrawing = false;
        m_mouseEraser = false;
        m_backend->endStroke();
        event->accept();
        return;
    }
    updateHover(event->position(), true);
    m_backend->extendStroke(canvasPos, 0.55);
    event->accept();
}

void SketchCanvas::mouseReleaseEvent(QMouseEvent *event) {
    if (m_tabletActive || !m_backend || !m_mouseDrawing)
        return;
    m_mouseDrawing = false;
    m_mouseEraser = false;
    m_backend->endStroke();
    event->accept();
}

void SketchCanvas::hoverMoveEvent(QHoverEvent *event) {
    if (m_hoverEraser) {
        m_hoverEraser = false;
        emit hoverChanged();
    }
    updateHover(event->position(), true);
    event->accept();
}

void SketchCanvas::hoverLeaveEvent(QHoverEvent *event) {
    updateHover(m_hoverPos, false);
    event->accept();
}

void SketchCanvas::paint(QPainter *painter) {
    if (!m_backend)
        return;
    m_backend->paintCanvas(*painter, boundingRect().size());
}
