#include "VtsFaceTracker.hpp"
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTest>
#include <QWebSocketServer>

class VtsFaceTrackerTests : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void authenticatesAndFallsBack()
    {
        QWebSocketServer server(QStringLiteral("mock VTS"), QWebSocketServer::NonSecureMode);
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        connect(&server, &QWebSocketServer::newConnection, &server, [&] {
            auto* client = server.nextPendingConnection();
            connect(client, &QWebSocket::textMessageReceived, client, [client](const QString& text) {
                const QString type = QJsonDocument::fromJson(text.toUtf8()).object().value("messageType").toString();
                QJsonObject data;
                QString response;
                if (type == "AuthenticationTokenRequest") { response = "AuthenticationTokenResponse"; data = {{"authenticationToken", "test-token"}}; }
                else if (type == "AuthenticationRequest") { response = "AuthenticationResponse"; data = {{"authenticated", true}}; }
                else if (type == "FaceFoundRequest") { response = "FaceFoundResponse"; data = {{"found", true}}; }
                else if (type == "InputParameterListRequest") {
                    response = "InputParameterListResponse";
                    data = {{"defaultParameters", QJsonArray{QJsonObject{{"name", "FaceAngleX"}, {"value", 12}}, QJsonObject{{"name", "FaceAngleY"}, {"value", -4}}}}};
                }
                if (!response.isEmpty()) client->sendTextMessage(QString::fromUtf8(QJsonDocument(QJsonObject{{"messageType", response}, {"data", data}}).toJson(QJsonDocument::Compact)));
            });
        });
        VtsFaceTracker tracker(nullptr, server.serverPort());
        QSignalSpy samples(&tracker, &VtsFaceTracker::sample);
        tracker.setEnabled(true);
        QTRY_VERIFY_WITH_TIMEOUT(samples.count() > 0, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(samples.last().at(1).toBool(), 3000);
        QCOMPARE(samples.last().at(0).toJsonObject().value("FaceAngleX").toInt(), 12);
        tracker.setEnabled(false);
        QVERIFY(!samples.last().at(1).toBool());
        QVERIFY(!tracker.enabled());
    }
};
QTEST_GUILESS_MAIN(VtsFaceTrackerTests)
#include "VtsFaceTrackerTests.moc"
