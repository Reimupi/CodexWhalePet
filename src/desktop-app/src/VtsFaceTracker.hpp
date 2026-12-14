#pragma once
#include <QObject>
#include <QJsonObject>
#include <QTimer>
#include <QElapsedTimer>
#include <QWebSocket>

class VtsFaceTracker final : public QObject
{
    Q_OBJECT
public:
    explicit VtsFaceTracker(QObject* parent = nullptr, quint16 port = 8001);
    void setEnabled(bool enabled);
    bool enabled() const { return enabled_; }
Q_SIGNALS:
    void sample(const QJsonObject& values, bool found);
    void statusChanged(const QString& status);
private:
    void send(const QString& type, const QJsonObject& data = {});
    void receive(const QString& text);
    QWebSocket socket_;
    QTimer timer_;
    bool enabled_ = false;
    bool authenticated_ = false;
    bool found_ = false;
    int ticks_ = 0;
    QElapsedTimer faceReceived_;
    QElapsedTimer valuesReceived_;
    QString token_;
    quint16 port_;
};
