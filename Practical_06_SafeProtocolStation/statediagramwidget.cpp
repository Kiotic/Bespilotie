#include "statediagramwidget.h"

#include <QPainter>
#include <QPainterPath>
#include <QTimer>
#include <QtMath>

namespace {
const QSizeF kNodeSize(92, 34);
}

StateDiagramWidget::StateDiagramWidget(QWidget *parent)
    : QWidget(parent)
{
    setMinimumHeight(230);
    m_animation = new QTimer(this);
    m_animation->setInterval(100);
    connect(m_animation, &QTimer::timeout, this, [this]() { update(); });
    m_animation->start();
}

QColor StateDiagramWidget::modeColor(FlightMode mode)
{
    switch (mode) {
    case FlightMode::Idle: return QColor(130, 140, 160);
    case FlightMode::Armed: return QColor(230, 180, 50);
    case FlightMode::Fault: return QColor(225, 70, 85);
    default: return QColor(40, 190, 110);
    }
}

void StateDiagramWidget::onModeChanged(FlightMode mode)
{
    m_previous = m_current;
    m_current = mode;
    m_lastTransition.start();
    update();
}

void StateDiagramWidget::onTransitionRejected(FlightMode from, FlightMode to, const QString &)
{
    m_rejectedFrom = from;
    m_rejectedTo = to;
    m_lastRejection.start();
    update();
}

QPointF StateDiagramWidget::nodeCenter(FlightMode mode) const
{
    const double w = width();
    const double h = height();
    switch (mode) {
    case FlightMode::Idle: return {w * 0.09, h * 0.28};
    case FlightMode::Armed: return {w * 0.29, h * 0.28};
    case FlightMode::Takeoff: return {w * 0.50, h * 0.28};
    case FlightMode::Cruise: return {w * 0.71, h * 0.28};
    case FlightMode::Return: return {w * 0.91, h * 0.28};
    case FlightMode::Land: return {w * 0.71, h * 0.78};
    case FlightMode::Fault: return {w * 0.29, h * 0.78};
    }
    return {};
}

void StateDiagramWidget::drawEdge(QPainter &painter, FlightMode from, FlightMode to, const QColor &color,
                                  qreal width, Qt::PenStyle style) const
{
    const QPointF a = nodeCenter(from);
    const QPointF b = nodeCenter(to);
    const QPointF d = b - a;
    const double length = std::hypot(d.x(), d.y());
    if (length < 1.0) {
        return;
    }
    const QPointF unit = d / length;
    const QPointF normal(-unit.y(), unit.x());

    double bend = 16.0;
    if (from == FlightMode::Land && to == FlightMode::Idle) {
        bend = -60.0;
    }
    const QPointF control = (a + b) / 2.0 + normal * bend;

    auto border = [](const QPointF &center, const QPointF &direction) {
        const double tx = qAbs(direction.x()) > 1e-6 ? (kNodeSize.width() / 2 + 4) / qAbs(direction.x()) : 1e9;
        const double ty = qAbs(direction.y()) > 1e-6 ? (kNodeSize.height() / 2 + 4) / qAbs(direction.y()) : 1e9;
        return center + direction * qMin(tx, ty);
    };
    auto normalized = [](const QPointF &v) {
        const double l = std::hypot(v.x(), v.y());
        return l > 0 ? v / l : v;
    };

    const QPointF start = border(a, normalized(control - a));
    const QPointF end = border(b, normalized(control - b));

    QPainterPath path(start);
    path.quadTo(control, end);
    painter.setPen(QPen(color, width, style, Qt::RoundCap));
    painter.setBrush(Qt::NoBrush);
    painter.drawPath(path);

    const QPointF dir = normalized(end - control);
    const QPointF side(-dir.y(), dir.x());
    QPolygonF head;
    head << end << end - dir * 10 + side * 5 << end - dir * 10 - side * 5;
    painter.setPen(Qt::NoPen);
    painter.setBrush(color);
    painter.drawPolygon(head);
}

void StateDiagramWidget::paintEvent(QPaintEvent *)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.fillRect(rect(), QColor(16, 22, 36));

    const auto transitions = FlightStateMachine::allowedTransitions();
    for (const auto &t : transitions) {
        drawEdge(painter, t.first, t.second, QColor(90, 105, 135), 1.4, Qt::SolidLine);
    }

    if (m_lastTransition.isValid() && m_lastTransition.elapsed() < 2500 && m_previous != m_current) {
        drawEdge(painter, m_previous, m_current, QColor(62, 224, 137), 3.5, Qt::SolidLine);
    }
    const bool showRejection = m_lastRejection.isValid() && m_lastRejection.elapsed() < 3000;
    if (showRejection && m_rejectedFrom != m_rejectedTo) {
        drawEdge(painter, m_rejectedFrom, m_rejectedTo, QColor(255, 92, 108), 3.0, Qt::DashLine);
    }

    QFont font = painter.font();
    font.setBold(true);
    painter.setFont(font);

    for (int i = 0; i <= int(FlightMode::Fault); ++i) {
        const FlightMode mode = FlightMode(i);
        const QPointF center = nodeCenter(mode);
        const QRectF box(center - QPointF(kNodeSize.width() / 2, kNodeSize.height() / 2), kNodeSize);
        const bool active = mode == m_current;
        const QColor color = modeColor(mode);

        if (active) {
            QColor glow = color;
            glow.setAlpha(70);
            painter.setPen(Qt::NoPen);
            painter.setBrush(glow);
            painter.drawRoundedRect(box.adjusted(-6, -6, 6, 6), 14, 14);
        }
        painter.setPen(QPen(showRejection && mode == m_rejectedTo ? QColor(255, 92, 108) : color, active ? 2.5 : 1.5));
        painter.setBrush(active ? color : QColor(28, 36, 54));
        painter.drawRoundedRect(box, 10, 10);
        painter.setPen(active ? QColor(10, 14, 24) : QColor(226, 232, 245));
        painter.drawText(box, Qt::AlignCenter, FlightStateMachine::modeName(mode));
    }

    if (showRejection) {
        painter.setPen(QColor(255, 92, 108));
        painter.drawText(QRectF(8, height() - 22, width() - 16, 18), Qt::AlignLeft,
                         QString("Запрещено: %1 → %2")
                             .arg(FlightStateMachine::modeName(m_rejectedFrom),
                                  FlightStateMachine::modeName(m_rejectedTo)));
    }
}
