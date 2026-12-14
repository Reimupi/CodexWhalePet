#include "ExpressionEditor.hpp"
#include "ExpressionBindings.hpp"
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QVBoxLayout>

bool editExpressionBindings(QWidget* parent, const QString& modelDir, const QString& modelName,
                            const std::function<void(const QJsonArray&, bool)>& preview)
{
    QDialog dialog(parent, Qt::Window | Qt::WindowStaysOnTopHint);
    dialog.setWindowTitle(QStringLiteral("状态表情设置"));
    dialog.resize(420, 530);
    auto* layout = new QVBoxLayout(&dialog);
    auto* info = new QLabel(QStringLiteral("勾选表情即可预览，可同时选择多个。保存后应用，取消则恢复。"), &dialog);
    info->setWordWrap(true);
    layout->addWidget(info);
    auto* states = new QComboBox(&dialog);
    states->addItem(QStringLiteral("待机"), QStringLiteral("idle"));
    states->addItem(QStringLiteral("思考中"), QStringLiteral("thinking"));
    states->addItem(QStringLiteral("工作中"), QStringLiteral("working"));
    states->addItem(QStringLiteral("等待批准"), QStringLiteral("approval"));
    layout->addWidget(states);
    auto* list = new QListWidget(&dialog);
    layout->addWidget(list, 1);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Save)->setText(QStringLiteral("保存"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    layout->addWidget(buttons);

    QJsonObject bindings = ExpressionBindings::load(modelDir, modelName);
    int current = 0;
    const QDir expressionDir(QDir(modelDir).filePath(QStringLiteral("Exp3")));
    const QStringList files = expressionDir.entryList({QStringLiteral("*.exp3.json")}, QDir::Files, QDir::Name);
    const auto selectedExpressions = [&] {
        QJsonArray selected;
        for (int i = 0; i < list->count(); ++i)
            if (list->item(i)->checkState() == Qt::Checked) selected.append(list->item(i)->data(Qt::UserRole).toString());
        return selected;
    };
    const auto capture = [&] {
        bindings.insert(states->itemData(current).toString(), selectedExpressions());
    };
    const auto populate = [&](int index) {
        const QSignalBlocker blocker(list);
        list->clear();
        current = index;
        QSet<QString> selected;
        for (const auto& item : bindings.value(states->itemData(index).toString()).toArray()) selected.insert(item.toString());
        for (const QString& file : files)
        {
            const QString path = QStringLiteral("Exp3/") + file;
            QString label = file;
            label.chop(QStringLiteral(".exp3.json").size());
            auto* item = new QListWidgetItem(label, list);
            item->setData(Qt::UserRole, path);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(selected.contains(path) ? Qt::Checked : Qt::Unchecked);
            selected.remove(path);
        }
        // Keep unavailable bindings visible and preserved until explicitly unchecked.
        for (const QString& path : selected)
        {
            auto* item = new QListWidgetItem(QStringLiteral("文件缺失：%1").arg(path), list);
            item->setData(Qt::UserRole, path);
            item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
            item->setCheckState(Qt::Checked);
        }
    };
    populate(0);
    if (preview) preview(selectedExpressions(), true);
    QObject::connect(list, &QListWidget::itemChanged, &dialog, [&](QListWidgetItem*) {
        if (preview) preview(selectedExpressions(), true);
    });
    QObject::connect(states, &QComboBox::currentIndexChanged, &dialog, [&](int index) {
        capture(); populate(index);
        if (preview) preview(selectedExpressions(), true);
    });
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        capture();
        QString error;
        if (!ExpressionBindings::save(modelName, bindings, &error))
        {
            QMessageBox::warning(&dialog, QStringLiteral("保存失败"), error);
            return;
        }
        dialog.accept();
    });
    const bool saved = dialog.exec() == QDialog::Accepted;
    if (preview) preview({}, false);
    return saved;
}
