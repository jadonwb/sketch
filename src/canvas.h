#pragma once

#include <QPointF>
#include <QQuickPaintedItem>

class Backend;

class SketchCanvas : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(Backend *controller READ controller WRITE setController NOTIFY controllerChanged)
    Q_PROPERTY(bool hovering READ hovering NOTIFY hoverChanged)
    Q_PROPERTY(bool hoverOnSheet READ hoverOnSheet NOTIFY hoverChanged)
    Q_PROPERTY(qreal hoverX READ hoverX NOTIFY hoverChanged)
    Q_PROPERTY(qreal hoverY READ hoverY NOTIFY hoverChanged)
    Q_PROPERTY(qreal hoverRadius READ hoverRadius NOTIFY hoverChanged)

public:
    explicit SketchCanvas(QQuickItem *parent = nullptr);

    Backend *controller() const { return m_backend; }
    void setController(Backend *backend);

    bool hovering() const { return m_hovering; }
    bool hoverOnSheet() const;
    qreal hoverX() const { return m_hoverPos.x(); }
    qreal hoverY() const { return m_hoverPos.y(); }
    qreal hoverRadius() const;

    Q_INVOKABLE void stylusPress(qreal x, qreal y, qreal pressure, bool isEraser);
    Q_INVOKABLE void stylusMove(qreal x, qreal y, qreal pressure, bool isEraser);
    Q_INVOKABLE void stylusRelease();
    Q_INVOKABLE void stylusHover(qreal x, qreal y, bool isEraser);
    Q_INVOKABLE void stylusHoverLeave();

    void paint(QPainter *painter) override;

signals:
    void controllerChanged();
    void hoverChanged();

protected:
    bool event(QEvent *e) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void hoverMoveEvent(QHoverEvent *event) override;
    void hoverLeaveEvent(QHoverEvent *event) override;

private:
    bool mapToCanvas(const QPointF &viewPos, QPointF *canvasPos, bool requireInside) const;
    bool isFreehandTool() const;
    void updateHover(const QPointF &viewPos, bool active);

    Backend *m_backend = nullptr;
    bool m_tabletActive = false;
    bool m_mouseDrawing = false;
    bool m_mouseEraser = false;
    bool m_hovering = false;
    bool m_hoverEraser = false;
    QPointF m_hoverPos;
};
