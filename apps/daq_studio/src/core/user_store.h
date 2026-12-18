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


#pragma once

#include <QString>
#include <QStringList>

#include <optional>
#include <vector>

namespace daq_studio
{

enum class Role
{
    Operator,  // run acquisition, record, run test sequences, view and export
    Engineer,  // + devices, channel settings, math channels, project files
    Admin,     // + user management
};

enum class Permission
{
    Acquire,
    Record,
    RunSequence,
    EditChannels,
    ManageDevices,
    EditMath,
    ProjectFiles,
    ManageUsers,
};

bool roleAllows(Role role, Permission permission);
QString roleName(Role role);       // localized text
QString roleKey(Role role);        // stable key stored in the file
Role roleFromKey(const QString& key);

struct UserInfo
{
    QString name;
    Role role = Role::Operator;
};

// Local user list (JSON file). Passwords are stored as salted, iterated SHA-256 hashes, never as text.
// While the list is empty nobody has to log in and everything is allowed.
class UserStore
{
public:
    explicit UserStore(QString path);

    static QString defaultPath();

    bool hasUsers() const { return !users_.empty(); }
    std::vector<UserInfo> users() const;
    // Each returns an empty string on success, otherwise a readable error.
    QString addUser(const QString& name, const QString& password, Role role);
    QString removeUser(const QString& name);
    QString clearAll();   // deletes every user: the program starts without login again
    QString setPassword(const QString& name, const QString& password);
    QString setRole(const QString& name, Role role);

    std::optional<UserInfo> authenticate(const QString& name, const QString& password) const;

private:
    struct Entry
    {
        QString name;
        Role role = Role::Operator;
        QString salt;
        QString hash;
    };
    static QString hashPassword(const QString& password, const QString& salt);
    Entry* find(const QString& name);
    int adminCount() const;
    QString save() const;
    void load();

    QString path_;
    std::vector<Entry> users_;
};

}  // namespace daq_studio
