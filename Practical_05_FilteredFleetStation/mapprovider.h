#ifndef MAPPROVIDER_H
#define MAPPROVIDER_H

#include <QObject>
#include <QImage>
#include <QString>
#include <QPoint>
#include <QPointF>
#include <QMap>
#include <QPair>
#include <QSet>

class QNetworkAccessManager;
class QNetworkReply;

class MapProvider
{
public:
    virtual ~MapProvider() = default;
    virtual QImage tile(int zoom, int x, int y) const = 0;
    virtual QString name() const = 0;

    static QPoint latLonToTile(double lat, double lon, int zoom);
    static QPointF latLonToPixel(double lat, double lon, int zoom);

    static constexpr int TILE_SIZE = 256;
};

class OfflineTileProvider : public MapProvider
{
public:
    QImage tile(int zoom, int x, int y) const override;
    QString name() const override;
};

class NetworkTileProvider : public QObject, public MapProvider
{
    Q_OBJECT

public:
    explicit NetworkTileProvider(QObject *parent = nullptr);

    QImage tile(int zoom, int x, int y) const override;
    QString name() const override;

    int networkRequests() const;
    int cacheHits() const;

signals:
    void tileReady();

private slots:
    void onReplyFinished(QNetworkReply *reply);

private:
    static QImage placeholder(const QString &text);

    QNetworkAccessManager *m_network = nullptr;
    mutable QMap<QPair<int, int>, QImage> m_cache;
    mutable QSet<QPair<int, int>> m_pending;
    mutable int m_networkRequests = 0;
    mutable int m_cacheHits = 0;
};

#endif
