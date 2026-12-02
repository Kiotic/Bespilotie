#ifndef STATEDIAGRAMWIDGET_H
#define STATEDIAGRAMWIDGET_H

#include <QWidget>
#include <QElapsedTimer>
#include <QPointF>
#include <QColor>
#include "flightstatemachine.h"

class QTimer;
class QPainter;

class StateDiagramWidget : public QWidget
{
    Q_OBJECT

public:
    explicit StateDiagramWidget(QWidget *parent = nullptr);

    static QColor modeColor(FlightMode mode);

public slots:
    void onModeChanged(FlightMode mode);
    void onTransitionRejected(FlightMode from, FlightMode to, const QString &reason);

protected:
    void paintEvent(QPaintEvent *event) override;

private:
    QPointF nodeCenter(FlightMode mode) const;
    void drawEdge(QPainter &painter, FlightMode from, FlightMode to, const QColor &color,
                  qreal width, Qt::PenStyle style) const;

    FlightMode m_current = FlightMode::Idle;
    FlightMode m_previous = FlightMode::Idle;
    FlightMode m_rejectedFrom = FlightMode::Idle;
    FlightMode m_rejectedTo = FlightMode::Idle;
    QElapsedTimer m_lastTransition;
    QElapsedTimer m_lastRejection;
    QTimer *m_animation = nullptr;
};

#endif
