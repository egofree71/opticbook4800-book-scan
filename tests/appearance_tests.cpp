// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/**
 * @file
 * @brief Checks the embedded theme and styled spin-box controls without SANE.
 */
#include "Appearance.h"
#include <QApplication>
#include <QFile>
#include <QImage>
#include <QIcon>
#include <QWidget>
#include <QRegularExpression>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <cmath>
#include <QPushButton>
#include <QStyleOptionSpinBox>
#include <QTemporaryDir>
#include <QDir>
#include <QTest>
#include <iostream>
#include <stdexcept>

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

template<class SpinBox>
class TestSpinBox : public SpinBox {
public:
    QRect button(QStyle::SubControl control) const {
        QStyleOptionSpinBox option;
        this->initStyleOption(&option);
        return this->style()->subControlRect(QStyle::CC_SpinBox, &option, control, this);
    }
};
}

int main(int argc, char** argv) try {
    QApplication app(argc, argv);
    QTemporaryDir empty;
    require(empty.isValid() && QDir::setCurrent(empty.path()), "Empty working directory");
    book::applyDefaultAppearance(app);
    require(!app.styleSheet().isEmpty(), "Missing default stylesheet");
    const QImage fallback(":/application/scanner.png");
    require(fallback.size() == QSize(96, 96) && QFile::exists(":/application/scanner.svg"),
            "Missing embedded scanner icon resources");
    for (int size : {16, 24, 32, 48, 96})
        require(!app.windowIcon().pixmap(size, size).isNull(), "Missing application icon pixmap");
    QWidget window;
    require(window.windowIcon().cacheKey() == app.windowIcon().cacheKey(), "Window did not inherit application icon");
    auto urls = QRegularExpression(R"(url\(([^)]+)\))").globalMatch(app.styleSheet());
    int count = 0;
    while (urls.hasNext()) {
        const auto path = urls.next().captured(1);
        require(path.startsWith(":/styles/") && !QImage(path).isNull(), "Missing embedded arrow image");
        ++count;
    }
    require(count == 5, "Unexpected number of arrow resources");
    // Cancel uses the ordinary button palette; discarding a page remains destructive.
    QPushButton normal("Normal"), cancel("Cancel scan"), discard("Discard unsaved page");
    cancel.setObjectName("cancelScan");
    discard.setObjectName("discardPage");
    for (auto* button : {&normal, &cancel, &discard}) button->ensurePolished();
    for (auto role : {QPalette::Button, QPalette::ButtonText}) {
        require(cancel.palette().color(role) == normal.palette().color(role),
                "Cancel does not use the ordinary button palette");
        require(discard.palette().color(role) != normal.palette().color(role),
                "Discard lost its destructive palette");
    }
    TestSpinBox<QSpinBox> spin;
    spin.setRange(0, 10);
    spin.setValue(5);
    spin.resize(160, spin.sizeHint().height());
    spin.show();
    app.processEvents();
    const auto up = spin.button(QStyle::SC_SpinBoxUp);
    const auto down = spin.button(QStyle::SC_SpinBoxDown);
    require(!up.isEmpty() && !down.isEmpty() && !up.intersects(down), "Invalid spin-box button geometry");
    QTest::mouseClick(&spin, Qt::LeftButton, Qt::NoModifier, up.center());
    require(spin.value() == 6, "Increment failed");
    QTest::mouseClick(&spin, Qt::LeftButton, Qt::NoModifier, down.center());
    require(spin.value() == 5, "Decrement failed");
    spin.setValue(10);
    QTest::mouseClick(&spin, Qt::LeftButton, Qt::NoModifier, up.center());
    require(spin.value() == 10, "Maximum exceeded");
    spin.setValue(0);
    QTest::mouseClick(&spin, Qt::LeftButton, Qt::NoModifier, down.center());
    require(spin.value() == 0, "Minimum exceeded");
    TestSpinBox<QDoubleSpinBox> gamma;
    gamma.setRange(0.01, 4.0);
    gamma.setDecimals(2);
    gamma.setSingleStep(0.01);
    gamma.setValue(1.0);
    gamma.resize(160, gamma.sizeHint().height());
    gamma.show();
    app.processEvents();
    require(gamma.size()==spin.size() &&
            gamma.button(QStyle::SC_SpinBoxUp)==up &&
            gamma.button(QStyle::SC_SpinBoxDown)==down,
            "Decimal spin-box styling differs from integer spin-box styling");
    QTest::mouseClick(&gamma, Qt::LeftButton, Qt::NoModifier, up.center());
    require(std::abs(gamma.value()-1.01)<1e-9, "Decimal increment failed");
    QTest::mouseClick(&gamma, Qt::LeftButton, Qt::NoModifier, down.center());
    require(std::abs(gamma.value()-1.0)<1e-9, "Decimal decrement failed");
    gamma.setValue(4.0);
    QTest::mouseClick(&gamma, Qt::LeftButton, Qt::NoModifier, up.center());
    require(gamma.value()==4.0, "Decimal maximum exceeded");
    gamma.setValue(0.01);
    QTest::mouseClick(&gamma, Qt::LeftButton, Qt::NoModifier, down.center());
    require(gamma.value()==0.01, "Decimal minimum exceeded");
    std::cout << "Embedded appearance and spin-box controls passed\n";
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
