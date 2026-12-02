#include "complementaryfilter.h"

ComplementaryFilter::ComplementaryFilter(double alpha)
    : m_alpha(alpha)
{
}

double ComplementaryFilter::update(double gyroRate, double accelAngle, double dt)
{
    const double gyroAngle = m_angle + gyroRate * dt;
    m_angle = m_alpha * gyroAngle + (1.0 - m_alpha) * accelAngle;
    return m_angle;
}

void ComplementaryFilter::reset(double value)
{
    m_angle = value;
}
