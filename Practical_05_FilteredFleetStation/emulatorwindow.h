#ifndef EMULATORWINDOW_H
#define EMULATORWINDOW_H

#include <QWidget>

class UavSimulator;
class QLabel;
class QPushButton;
class QSpinBox;
class QTimer;

class EmulatorWindow : public QWidget
{
    Q_OBJECT

public:
    EmulatorWindow(quint8 systemId, quint16 localPort, quint16 targetPort, QWidget *parent = nullptr);

private:
    void updateState(bool running);

    UavSimulator *m_simulator = nullptr;
    QSpinBox *m_spinSysid = nullptr;
    QPushButton *m_button = nullptr;
    QLabel *m_state = nullptr;
    QLabel *m_counter = nullptr;
    QTimer *m_refreshTimer = nullptr;
    quint16 m_targetPort = 14540;
};

#endif
