/*
 * Copyright 2022-2026 openDAQ d.o.o.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */


#include "ui/user_dialogs.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace daq_studio
{

std::optional<UserInfo> runLoginDialog(const UserStore& store, QWidget* parent)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("openDAQ Studio 登入"));
    auto* form = new QFormLayout(&dlg);
    auto* name = new QLineEdit(&dlg);
    auto* password = new QLineEdit(&dlg);
    password->setEchoMode(QLineEdit::Password);
    auto* error = new QLabel(&dlg);
    error->setStyleSheet(QStringLiteral("color:#d62728"));
    form->addRow(QObject::tr("使用者"), name);
    form->addRow(QObject::tr("密碼"), password);
    form->addRow(error);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    form->addRow(buttons);
    std::optional<UserInfo> result;
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg,
                     [&]
                     {
                         result = store.authenticate(name->text(), password->text());
                         if (result)
                             dlg.accept();
                         else
                         {
                             error->setText(QObject::tr("使用者或密碼錯誤"));
                             password->clear();
                         }
                     });
    if (dlg.exec() != QDialog::Accepted)
        return std::nullopt;
    return result;
}

UserManagerDialog::UserManagerDialog(UserStore& store, const QString& currentUser, QWidget* parent) : QDialog(parent), store_(store), currentUser_(currentUser)
{
    setWindowTitle(tr("使用者管理"));
    resize(420, 320);
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("建立第一位使用者後，下次啟動就需要登入。<br>操作員：擷取／錄製／測試程序；工程師：另可改裝置、通道、數學通道與專案；管理員：另可管理使用者。"), this));
    list_ = new QListWidget(this);
    layout->addWidget(list_, 1);
    auto* bar = new QHBoxLayout;
    auto* add = new QPushButton(tr("新增…"), this);
    auto* role = new QPushButton(tr("變更角色…"), this);
    auto* pw = new QPushButton(tr("重設密碼…"), this);
    auto* del = new QPushButton(tr("刪除"), this);
    auto* disable = new QPushButton(tr("停用登入…"), this);
    for (auto* b : {add, role, pw, del})
        bar->addWidget(b);
    layout->addLayout(bar);
    layout->addWidget(disable);
    auto* close = new QDialogButtonBox(QDialogButtonBox::Close, this);
    layout->addWidget(close);
    connect(close, &QDialogButtonBox::rejected, this, &QDialog::accept);

    auto report = [this](const QString& e)
    {
        if (!e.isEmpty())
            QMessageBox::warning(this, tr("使用者管理"), e);
        rebuild();
    };
    connect(add, &QPushButton::clicked, this,
            [this, report]
            {
                QDialog d(this);
                d.setWindowTitle(tr("新增使用者"));
                auto* form = new QFormLayout(&d);
                auto* n = new QLineEdit(&d);
                auto* p = new QLineEdit(&d);
                p->setEchoMode(QLineEdit::Password);
                auto* r = new QComboBox(&d);
                for (Role x : {Role::Operator, Role::Engineer, Role::Admin})
                    r->addItem(roleName(x), static_cast<int>(x));
                if (!store_.hasUsers())
                    r->setCurrentIndex(2);
                form->addRow(tr("名稱"), n);
                form->addRow(tr("密碼"), p);
                form->addRow(tr("角色"), r);
                auto* b = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &d);
                form->addRow(b);
                connect(b, &QDialogButtonBox::accepted, &d, &QDialog::accept);
                connect(b, &QDialogButtonBox::rejected, &d, &QDialog::reject);
                if (d.exec() == QDialog::Accepted)
                    report(store_.addUser(n->text(), p->text(), static_cast<Role>(r->currentData().toInt())));
            });
    connect(role, &QPushButton::clicked, this,
            [this, report]
            {
                const QString n = selectedName();
                if (n.isEmpty())
                    return;
                QStringList items;
                for (Role x : {Role::Operator, Role::Engineer, Role::Admin})
                    items << roleName(x);
                bool ok = false;
                const QString pick = QInputDialog::getItem(this, tr("變更角色"), tr("%1 的新角色").arg(n), items, 0, false, &ok);
                if (ok)
                    report(store_.setRole(n, static_cast<Role>(items.indexOf(pick))));
            });
    connect(pw, &QPushButton::clicked, this,
            [this, report]
            {
                const QString n = selectedName();
                if (n.isEmpty())
                    return;
                bool ok = false;
                const QString p = QInputDialog::getText(this, tr("重設密碼"), tr("%1 的新密碼").arg(n), QLineEdit::Password, QString(), &ok);
                if (ok)
                    report(store_.setPassword(n, p));
            });
    connect(del, &QPushButton::clicked, this,
            [this, report]
            {
                const QString n = selectedName();
                if (n.isEmpty())
                    return;
                if (n.compare(currentUser_, Qt::CaseInsensitive) == 0)
                {
                    report(tr("不能刪除目前登入的使用者"));
                    return;
                }
                report(store_.removeUser(n));
            });
    connect(disable, &QPushButton::clicked, this,
            [this, report]
            {
                if (QMessageBox::question(this, tr("停用登入"), tr("這會刪除所有使用者，之後啟動程式不再需要登入。要繼續嗎？")) != QMessageBox::Yes)
                    return;
                const QString e = store_.clearAll();
                report(e);
                if (e.isEmpty())
                    accept();
            });
    rebuild();
}

void UserManagerDialog::rebuild()
{
    list_->clear();
    for (const auto& u : store_.users())
    {
        auto* item = new QListWidgetItem(QStringLiteral("%1　（%2）").arg(u.name, roleName(u.role)));
        item->setData(Qt::UserRole, u.name);
        list_->addItem(item);
    }
}

QString UserManagerDialog::selectedName() const
{
    const auto* item = list_->currentItem();
    return item ? item->data(Qt::UserRole).toString() : QString();
}

}  // namespace daq_studio
