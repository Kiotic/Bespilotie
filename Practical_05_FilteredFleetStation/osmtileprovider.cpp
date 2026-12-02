#include "mapprovider.h"

#include <QPainter>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QNetworkReply>
#include <QUrl>
#include <QtMath>
#include <cmath>

QPoint MapProvider::latLonToTile(double lat, double lon, int zoom)
{
    const int n = 1 << zoom;
    const int x = static_cast<int>((lon + 180.0) / 360.0 * n);
    const double latRad = qDegreesToRadians(lat);
    const int y = static_cast<int>((1.0 - std::log(std::tan(latRad) + 1.0 / std::cos(latRad)) / M_PI) / 2.0 * n);
    return {x, y};
}

QPointF MapProvider::latLonToPixel(double lat, double lon, int zoom)
{
    const double n = static_cast<double>(1 << zoom);
    const double latRad = qDegreesToRadians(lat);
    const double x = (lon + 180.0) / 360.0 * n * TILE_SIZE;
    const double y = (1.0 - std::log(std::tan(latRad) + 1.0 / std::cos(latRad)) / M_PI) / 2.0 * n * TILE_SIZE;
    return {x, y};
}

QImage OfflineTileProvider::tile(int zoom, int x, int y) const
{
    QImage grid(TILE_SIZE, TILE_SIZE, QImage::Format_RGB32);
    grid.fill(QColor(36, 44, 62));

    QPainter p(&grid);
    p.setPen(QColor(60, 72, 98));
    for (int i = 32; i < TILE_SIZE; i += 32) {
        p.drawLine(i, 0, i, TILE_SIZE - 1);
        p.drawLine(0, i, TILE_SIZE - 1, i);
    }
    p.setPen(QColor(110, 125, 160));
    p.drawRect(0, 0, TILE_SIZE - 1, TILE_SIZE - 1);
    p.drawText(6, 16, QString("z%1  x%2  y%3").arg(zoom).arg(x).arg(y));
    return grid;
}

QString OfflineTileProvider::name() const
{
    return "Offline grid";
}

NetworkTileProvider::NetworkTileProvider(QObject *parent)
    : QObject(parent)
{
    m_network = new QNetworkAccessManager(this);
    connect(m_network, &QNetworkAccessManager::finished, this, &NetworkTileProvider::onReplyFinished);
}

QImage NetworkTileProvider::tile(int zoom, int x, int y) const
{
    const QPair<int, int> key(x, y);
    if (m_cache.contains(key)) {
        m_cacheHits++;
        return m_cache.value(key);
    }

    if (!m_pending.contains(key)) {
        m_pending.insert(key);
        m_networkRequests++;

        QNetworkRequest request(QUrl(QString("https://tile.openstreetmap.org/%1/%2/%3.png").arg(zoom).arg(x).arg(y)));
        request.setHeader(QNetworkRequest::UserAgentHeader, "Practical05GroundStation/1.0 (student project)");
        request.setAttribute(QNetworkRequest::User, QVariant(QPoint(x, y)));
        m_network->get(request);
    }
    return placeholder("загрузка…");
}

QString NetworkTileProvider::name() const
{
    return "OpenStreetMap";
}

int NetworkTileProvider::networkRequests() const { return m_networkRequests; }
int NetworkTileProvider::cacheHits() const { return m_cacheHits; }

void NetworkTileProvider::onReplyFinished(QNetworkReply *reply)
{
    const QPoint position = reply->request().attribute(QNetworkRequest::User).toPoint();
    const QPair<int, int> key(position.x(), position.y());
    m_pending.remove(key);

    QImage image;
    if (reply->error() == QNetworkReply::NoError) {
        image.loadFromData(reply->readAll());
    }
    if (image.isNull()) {
        image = placeholder("нет сети");
    }
    m_cache.insert(key, image);
    reply->deleteLater();
    emit tileReady();
}

QImage NetworkTileProvider::placeholder(const QString &text)
{
    QImage image(TILE_SIZE, TILE_SIZE, QImage::Format_RGB32);
    image.fill(QColor(28, 34, 48));
    QPainter p(&image);
    p.setPen(QColor(130, 140, 165));
    p.drawRect(0, 0, TILE_SIZE - 1, TILE_SIZE - 1);
    p.drawText(QRect(0, 0, TILE_SIZE, TILE_SIZE), Qt::AlignCenter, text);
    return image;
}
