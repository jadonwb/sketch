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
        connect(m_backend, &Backend::canvasChanged, this, [this] { update(); });
        connect(m_backend, &Backend::toolChanged, this, [this] { update(); });
        connect(m_backend, &Backend::sizeChanged, this, [this] { update(); });
        connect(m_backend, &Backend::colorChanged, this, [this] { update(); });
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
    m_hoverPos = viewPos;
    if (m_hovering != active) {
        m_hovering = active;
        emit hoverChanged();
    }
    update();
}

bool SketchCanvas::event(QEvent *e) {
    if (e->type() == QEvent::TabletPress || e->type() == QEvent::TabletMove || e->type() == QEvent::TabletRelease) {
        auto *te = static_cast<QTabletEvent *>(e);
        const QPointF localPos = te->position();
        if (!m_backend)
            return QQuickPaintedItem::event(e);

        const bool isEraser = te->pointerType() == QPointingDevice::PointerType::Eraser;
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
    m_mouseDrawing = true;
    updateHover(event->position(), true);
    m_backend->beginStroke(canvasPos, 0.55, false);
    event->accept();
}

void SketchCanvas::mouseMoveEvent(QMouseEvent *event) {
    if (m_tabletActive || !m_backend || !m_mouseDrawing)
        return;
    QPointF canvasPos;
    if (!mapToCanvas(event->position(), &canvasPos, isFreehandTool())) {
        m_mouseDrawing = false;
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
    m_backend->endStroke();
    event->accept();
}

void SketchCanvas::hoverMoveEvent(QHoverEvent *event) {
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

    // Hover cursor ring so screenless tablet input shows exact nib placement.
    if (m_hovering) {
        const QRectF target = m_backend->fitRect(boundingRect().size());
        if (target.contains(m_hoverPos)) {
            const qreal scale = target.width() / qMax(1, m_backend->canvasWidth());
            qreal radius = qMax<qreal>(3.0, m_backend->currentStrokeWidth() * scale * 0.5);
            if (m_backend->tool() == Backend::Eraser || m_backend->tool() == Backend::Highlighter)
                radius = qMax<qreal>(6.0, radius * 2.8);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(QPen(QColor(0, 0, 0, 160), 2.0));
            painter->setBrush(Qt::NoBrush);
            painter->drawEllipse(m_hoverPos, radius, radius);
            painter->setPen(QPen(QColor(255, 255, 255, 220), 1.0));
            painter->drawEllipse(m_hoverPos, radius + 1.0, radius + 1.0);
            painter->restore();
        }
    }
}
