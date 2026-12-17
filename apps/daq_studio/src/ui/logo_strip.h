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

#include <QWidget>

namespace daq_studio
{

// The logos of HBK, Tolsolution and openDAQ on a white rounded strip (the logos are dark and need a light ground in
// the dark theme too).
class LogoStrip : public QWidget
{
    Q_OBJECT

public:
    explicit LogoStrip(int logoHeight, QWidget* parent = nullptr);

    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;

private:
    int logoHeight_;
};

}  // namespace daq_studio
