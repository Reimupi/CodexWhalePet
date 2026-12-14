#include "VtsFaceTracker.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QUrl>

namespace {
const QString Plugin = QStringLiteral("DeepSeek Desktop Pet");
const QString Developer = QStringLiteral("Desktop Pet Local");
}

VtsFaceTracker::VtsFaceTracker(QObject* parent, quint16 port) : QObject(parent), port_(port)
{
    connect(&socket_, &QWebSocket::connected, this, [this] {
        Q_EMIT statusChanged(QStringLiteral("请在 VTube Studio 中允许插件连接"));
        if (token_.isEmpty()) send(QStringLiteral("AuthenticationTokenRequest"), {{"pluginName", Plugin}, {"pluginDeveloper", Developer}});
        else send(QStringLiteral("AuthenticationRequest"), {{"pluginName", Plugin}, {"pluginDeveloper", Developer}, {"authenticationToken", token_}});
    });
    connect(&socket_, &QWebSocket::textMessageReceived, this, &VtsFaceTracker::receive);
    connect(&socket_, &QWebSocket::disconnected, this, [this] {
        timer_.stop(); authenticated_ = false; found_ = false;
        Q_EMIT sample({}, false);
        if (enabled_) { enabled_ = false; Q_EMIT statusChanged(QStringLiteral("VTube Studio 未连接，已恢复鼠标追踪")); }
    });
    connect(&socket_, &QWebSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (!enabled_) return;
        enabled_ = false; timer_.stop(); authenticated_ = false; found_ = false;
        Q_EMIT sample({}, false);
        Q_EMIT statusChanged(QStringLiteral("无法连接 VTube Studio，请确认已开启插件 API"));
    });
    timer_.setInterval(100);
    connect(&timer_, &QTimer::timeout, this, [this] {
        if (!authenticated_) return;
        if ((faceReceived_.isValid() && faceReceived_.elapsed() > 1500)
            || (valuesReceived_.isValid() && valuesReceived_.elapsed() > 1500)) {
            found_ = false; Q_EMIT sample({}, false);
        }
        send(QStringLiteral("InputParameterListRequest"));
        if (++ticks_ % 3 == 0) send(QStringLiteral("FaceFoundRequest"));
    });
}
void VtsFaceTracker::setEnabled(bool enabled)
{
    if (enabled_ == enabled) return;
    enabled_ = enabled;
    if (enabled) { Q_EMIT statusChanged(QStringLiteral("正在连接 VTube Studio")); socket_.open(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(port_))); }
    else { timer_.stop(); authenticated_ = false; found_ = false; Q_EMIT sample({}, false); socket_.abort(); Q_EMIT statusChanged(QStringLiteral("面捕已关闭")); }
}
void VtsFaceTracker::send(const QString& type, const QJsonObject& data)
{
    socket_.sendTextMessage(QString::fromUtf8(QJsonDocument(QJsonObject{{"apiName", "VTubeStudioPublicAPI"}, {"apiVersion", "1.0"}, {"messageType", type}, {"data", data}}).toJson(QJsonDocument::Compact)));
}
void VtsFaceTracker::receive(const QString& text)
{
    const auto object = QJsonDocument::fromJson(text.toUtf8()).object();
    const auto type = object.value("messageType").toString();
    const auto data = object.value("data").toObject();
    if (type == "AuthenticationTokenResponse") {
        token_ = data.value("authenticationToken").toString();
        if (token_.isEmpty()) { setEnabled(false); return; }
        send("AuthenticationRequest", {{"pluginName", Plugin}, {"pluginDeveloper", Developer}, {"authenticationToken", token_}});
    } else if (type == "AuthenticationResponse") {
        if (!data.value("authenticated").toBool()) { token_.clear(); setEnabled(false); Q_EMIT statusChanged(QStringLiteral("VTube Studio 授权失败")); return; }
        authenticated_ = true; send("FaceFoundRequest"); timer_.start(); Q_EMIT statusChanged(QStringLiteral("面捕已连接，等待检测人脸"));
    } else if (type == "FaceFoundResponse") {
        const bool wasFound = found_;
        found_ = data.value("found").toBool();
        faceReceived_.restart();
        if (found_ != wasFound)
            Q_EMIT statusChanged(found_ ? QStringLiteral("面捕已检测到人脸") : QStringLiteral("未检测到人脸，已恢复鼠标追踪"));
        if (!found_) Q_EMIT sample({}, false);
    } else if (type == "InputParameterListResponse") {
        valuesReceived_.restart();
        QJsonObject values;
        for (const auto& item : data.value("defaultParameters").toArray()) {
            const auto parameter = item.toObject();
            if (parameter.value("value").isDouble()) values.insert(parameter.value("name").toString(), parameter.value("value"));
        }
        Q_EMIT sample(values, found_ && values.contains("FaceAngleX") && values.contains("FaceAngleY"));
    } else if (type == "APIError") {
        setEnabled(false); Q_EMIT statusChanged(QStringLiteral("VTube Studio 拒绝请求或授权"));
    }
}
