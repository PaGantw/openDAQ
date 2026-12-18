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

#include <QDialog>

#include <optional>

#include "core/user_store.h"

class QListWidget;

namespace daq_studio
{

// Asks for name and password until they are correct or the user cancels.
std::optional<UserInfo> runLoginDialog(const UserStore& store, QWidget* parent = nullptr);

// User management (administrators only): add, remove, change role or password.
class UserManagerDialog : public QDialog
{
    Q_OBJECT

public:
    UserManagerDialog(UserStore& store, const QString& currentUser, QWidget* parent = nullptr);

private:
    void rebuild();
    QString selectedName() const;

    UserStore& store_;
    QString currentUser_;
    QListWidget* list_ = nullptr;
};

}  // namespace daq_studio
