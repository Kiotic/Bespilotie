#ifndef KALMANFILTER1D_H
#define KALMANFILTER1D_H

class KalmanFilter1D
{
public:
    KalmanFilter1D(double processVar, double measVar);

    double update(double measurement, double dt);
    void reset(double value);

private:
    double m_estimate = 0.0;
    double m_covariance = 1.0;
    double m_velocity = 0.0;
    double m_processVar;
    double m_measVar;
};

#endif
