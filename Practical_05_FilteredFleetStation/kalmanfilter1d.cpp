#include "kalmanfilter1d.h"

KalmanFilter1D::KalmanFilter1D(double processVar, double measVar)
    : m_processVar(processVar),
      m_measVar(measVar)
{
}

double KalmanFilter1D::update(double measurement, double dt)
{
    if (dt <= 0.0) {
        return m_estimate;
    }

    m_estimate += m_velocity * dt;
    m_covariance += m_processVar;

    const double k = m_covariance / (m_covariance + m_measVar);
    m_estimate += k * (measurement - m_estimate);
    m_covariance *= (1.0 - k);
    m_velocity = k * (measurement - m_estimate) / dt;

    return m_estimate;
}

void KalmanFilter1D::reset(double value)
{
    m_estimate = value;
    m_covariance = 1.0;
    m_velocity = 0.0;
}
