#include "ExpressionEditor.hpp"
#include "ExpressionBindings.hpp"
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QListWidget>
#include <QPushButton>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <QTimer>
#include <QTest>

class ExpressionEditorTests : public QObject
{
    Q_OBJECT
private Q_SLOTS:
    void savesMultipleStates()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QByteArray old = qgetenv("WHALEMAID_TEST_STATE_DIRECTORY");
        qputenv("WHALEMAID_TEST_STATE_DIRECTORY", QDir(temp.path()).filePath("config").toUtf8());
        const auto restore = qScopeGuard([old] { if (old.isNull()) qunsetenv("WHALEMAID_TEST_STATE_DIRECTORY"); else qputenv("WHALEMAID_TEST_STATE_DIRECTORY", old); });
        QVERIFY(QDir().mkpath(QDir(temp.path()).filePath("Exp3")));
        for (const QString& name : {QStringLiteral("one.exp3.json"), QStringLiteral("two.exp3.json")}) {
            QFile file(QDir(temp.path()).filePath(QStringLiteral("Exp3/") + name));
            QVERIFY(file.open(QIODevice::WriteOnly)); file.write("{}");
        }
        QTimer::singleShot(100, [] {
            QDialog* dialog = nullptr;
            for (QWidget* widget : QApplication::topLevelWidgets())
                if ((dialog = qobject_cast<QDialog*>(widget))) break;
            QVERIFY(dialog);
            auto* combo = dialog->findChild<QComboBox*>();
            auto* list = dialog->findChild<QListWidget*>();
            auto* buttons = dialog->findChild<QDialogButtonBox*>();
            QVERIFY(combo && list && buttons);
            QCOMPARE(list->count(), 2);
            list->item(0)->setCheckState(Qt::Checked);
            combo->setCurrentIndex(2);
            list->item(1)->setCheckState(Qt::Checked);
            buttons->button(QDialogButtonBox::Save)->click();
        });
        QList<QPair<QJsonArray, bool>> previews;
        QVERIFY(editExpressionBindings(nullptr, temp.path(), QStringLiteral("editor-test"),
            [&previews](const QJsonArray& values, bool active) { previews.append({values, active}); }));
        const auto saved = ExpressionBindings::load(temp.path(), QStringLiteral("editor-test"));
        QCOMPARE(saved.value("idle").toArray().first().toString(), QStringLiteral("Exp3/one.exp3.json"));
        QCOMPARE(saved.value("working").toArray().first().toString(), QStringLiteral("Exp3/two.exp3.json"));
        QVERIFY(previews.size() >= 4);
        QVERIFY(previews.at(1).second);
        QCOMPARE(previews.at(1).first.first().toString(), QStringLiteral("Exp3/one.exp3.json"));
        QVERIFY(!previews.last().second);
    }
    void cancelEndsPreviewWithoutSaving()
    {
        QTemporaryDir temp;
        QVERIFY(temp.isValid());
        const QByteArray old = qgetenv("WHALEMAID_TEST_STATE_DIRECTORY");
        qputenv("WHALEMAID_TEST_STATE_DIRECTORY", QDir(temp.path()).filePath("config").toUtf8());
        const auto restore = qScopeGuard([old] { if (old.isNull()) qunsetenv("WHALEMAID_TEST_STATE_DIRECTORY"); else qputenv("WHALEMAID_TEST_STATE_DIRECTORY", old); });
        QVERIFY(QDir().mkpath(QDir(temp.path()).filePath("Exp3")));
        QFile file(QDir(temp.path()).filePath("Exp3/one.exp3.json"));
        QVERIFY(file.open(QIODevice::WriteOnly)); file.write("{}"); file.close();
        QTimer::singleShot(100, [] {
            QDialog* dialog = nullptr;
            for (QWidget* widget : QApplication::topLevelWidgets())
                if ((dialog = qobject_cast<QDialog*>(widget))) break;
            QVERIFY(dialog);
            auto* list = dialog->findChild<QListWidget*>();
            auto* buttons = dialog->findChild<QDialogButtonBox*>();
            QVERIFY(list && buttons && list->count() == 1);
            list->item(0)->setCheckState(Qt::Checked);
            buttons->button(QDialogButtonBox::Cancel)->click();
        });
        QList<QPair<QJsonArray, bool>> previews;
        QVERIFY(!editExpressionBindings(nullptr, temp.path(), QStringLiteral("cancel-test"),
            [&previews](const QJsonArray& values, bool active) { previews.append({values, active}); }));
        QVERIFY(previews.size() >= 3);
        QCOMPARE(previews.at(1).first.first().toString(), QStringLiteral("Exp3/one.exp3.json"));
        QVERIFY(!previews.last().second);
        QVERIFY(!QFile::exists(ExpressionBindings::overridePath(QStringLiteral("cancel-test"))));
    }
};
QTEST_MAIN(ExpressionEditorTests)
#include "ExpressionEditorTests.moc"
