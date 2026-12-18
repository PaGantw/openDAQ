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


#include "core/user_store.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QObject>
#include <QRandomGenerator>
#include <QStandardPaths>

namespace daq_studio
{

bool roleAllows(Role role, Permission p)
{
    switch (p)
    {
        case Permission::Acquire:
        case Permission::Record:
        case Permission::RunSequence:
            return true;
        case Permission::EditChannels:
        case Permission::ManageDevices:
        case Permission::EditMath:
        case Permission::ProjectFiles:
            return role == Role::Engineer || role == Role::Admin;
        case Permission::ManageUsers:
            return role == Role::Admin;
    }
    return false;
}

QString roleName(Role role)
{
    switch (role)
    {
        case Role::Operator: return QObject::tr("操作員");
        case Role::Engineer: return QObject::tr("工程師");
        case Role::Admin: return QObject::tr("管理員");
    }
    return {};
}

QString roleKey(Role role)
{
    switch (role)
    {
        case Role::Operator: return QStringLiteral("operator");
        case Role::Engineer: return QStringLiteral("engineer");
        case Role::Admin: return QStringLiteral("admin");
    }
    return QStringLiteral("operator");
}

Role roleFromKey(const QString& key)
{
    if (key == QLatin1String("admin"))
        return Role::Admin;
    if (key == QLatin1String("engineer"))
        return Role::Engineer;
    return Role::Operator;
}

UserStore::UserStore(QString path) : path_(std::move(path))
{
    load();
}

QString UserStore::defaultPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) + QStringLiteral("/users.json");
}

QString UserStore::hashPassword(const QString& password, const QString& salt)
{
    QByteArray h = (salt + password).toUtf8();
    for (int i = 0; i < 20000; ++i)
        h = QCryptographicHash::hash(h + salt.toUtf8(), QCryptographicHash::Sha256);
    return QString::fromLatin1(h.toHex());
}

UserStore::Entry* UserStore::find(const QString& name)
{
    for (auto& e : users_)
        if (e.name.compare(name, Qt::CaseInsensitive) == 0)
            return &e;
    return nullptr;
}

int UserStore::adminCount() const
{
    int n = 0;
    for (const auto& e : users_)
        n += e.role == Role::Admin ? 1 : 0;
    return n;
}

std::vector<UserInfo> UserStore::users() const
{
    std::vector<UserInfo> out;
    for (const auto& e : users_)
        out.push_back({e.name, e.role});
    return out;
}

QString UserStore::addUser(const QString& rawName, const QString& password, Role role)
{
    const QString name = rawName.trimmed();
    if (name.isEmpty())
        return QObject::tr("請輸入使用者名稱");
    if (password.size() < 4)
        return QObject::tr("密碼至少 4 個字元");
    if (find(name))
        return QObject::tr("使用者已存在");
    if (users_.empty() && role != Role::Admin)
        return QObject::tr("第一位使用者必須是管理員");
    Entry e;
    e.name = name;
    e.role = role;
    e.salt = QString::number(QRandomGenerator::system()->generate64(), 16) + QString::number(QRandomGenerator::system()->generate64(), 16);
    e.hash = hashPassword(password, e.salt);
    users_.push_back(e);
    return save();
}

QString UserStore::removeUser(const QString& name)
{
    auto* e = find(name);
    if (!e)
        return QObject::tr("找不到使用者");
    if (e->role == Role::Admin && adminCount() <= 1)
        return QObject::tr("不能刪除最後一位管理員");
    users_.erase(users_.begin() + (e - users_.data()));
    return save();
}

QString UserStore::clearAll()
{
    const auto before = users_;
    users_.clear();
    const QString error = save();
    if (!error.isEmpty())
        users_ = before;  // still in the file, so the login stays on
    return error;
}

QString UserStore::setPassword(const QString& name, const QString& password)
{
    auto* e = find(name);
    if (!e)
        return QObject::tr("找不到使用者");
    if (password.size() < 4)
        return QObject::tr("密碼至少 4 個字元");
    e->salt = QString::number(QRandomGenerator::system()->generate64(), 16) + QString::number(QRandomGenerator::system()->generate64(), 16);
    e->hash = hashPassword(password, e->salt);
    return save();
}

QString UserStore::setRole(const QString& name, Role role)
{
    auto* e = find(name);
    if (!e)
        return QObject::tr("找不到使用者");
    if (e->role == Role::Admin && role != Role::Admin && adminCount() <= 1)
        return QObject::tr("不能降級最後一位管理員");
    e->role = role;
    return save();
}

std::optional<UserInfo> UserStore::authenticate(const QString& name, const QString& password) const
{
    for (const auto& e : users_)
        if (e.name.compare(name.trimmed(), Qt::CaseInsensitive) == 0)
        {
            if (hashPassword(password, e.salt) == e.hash)
                return UserInfo{e.name, e.role};
            return std::nullopt;
        }
    return std::nullopt;
}

QString UserStore::save() const
{
    QJsonArray arr;
    for (const auto& e : users_)
    {
        QJsonObject o;
        o[QStringLiteral("name")] = e.name;
        o[QStringLiteral("role")] = roleKey(e.role);
        o[QStringLiteral("salt")] = e.salt;
        o[QStringLiteral("hash")] = e.hash;
        arr.append(o);
    }
    QJsonObject root;
    root[QStringLiteral("format")] = QStringLiteral("daq-studio-users");
    root[QStringLiteral("users")] = arr;
    QDir().mkpath(QFileInfo(path_).absolutePath());
    QFile f(path_);
    if (!f.open(QIODevice::WriteOnly))
        return QObject::tr("無法寫入使用者檔：%1").arg(path_);
    f.write(QJsonDocument(root).toJson());
    return {};
}

void UserStore::load()
{
    users_.clear();
    QFile f(path_);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    for (const auto& v : doc.object()[QStringLiteral("users")].toArray())
    {
        const auto o = v.toObject();
        Entry e;
        e.name = o[QStringLiteral("name")].toString();
        e.role = roleFromKey(o[QStringLiteral("role")].toString());
        e.salt = o[QStringLiteral("salt")].toString();
        e.hash = o[QStringLiteral("hash")].toString();
        if (!e.name.isEmpty() && !e.hash.isEmpty())
            users_.push_back(e);
    }
}

}  // namespace daq_studio
