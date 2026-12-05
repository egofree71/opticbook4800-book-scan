// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Staged JPEG quality and TIFF compression controls.
 */
#include "FormatSettingsDialog.h"
#include "Appearance.h"
#include <QCheckBox>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QIcon>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

namespace book {
FormatSettingsDialog::FormatSettingsDialog(QDialog& dialog, const QString& format, Values initial, const QIcon& cancelIcon)
    : initial_(initial) {
    dialog.setObjectName("formatSettingsDialog");
    dialog.setWindowTitle(format=="jpg"?QCoreApplication::translate("book::MainWindow", "JPEG settings"):QCoreApplication::translate("book::MainWindow", "TIFF settings"));
    auto* layout=new QVBoxLayout(&dialog);
    if(format=="jpg") {
        auto* form=new QFormLayout;
        layout->addLayout(form);
        quality_=createSpinBox(1,100,initial.quality,&dialog);
        quality_->setObjectName("preferenceQuality");
        quality_->setSuffix(" %");
        quality_->ensurePolished();
        quality_->setFixedWidth(quality_->sizeHint().width());
        auto* slider=new QSlider(Qt::Horizontal,&dialog);
        slider->setObjectName("preferenceQualitySlider");
        slider->setAccessibleName(QCoreApplication::translate("book::MainWindow", "Quality"));
        slider->setRange(1,100);
        slider->setSingleStep(1);
        slider->setValue(quality_->value());
        QObject::connect(slider,&QSlider::valueChanged,quality_,&QSpinBox::setValue);
        QObject::connect(quality_,qOverload<int>(&QSpinBox::valueChanged),slider,&QSlider::setValue);
        form->setHorizontalSpacing(16);
        form->addRow(QCoreApplication::translate("book::MainWindow", "Quality"),createSliderRow(slider,quality_,&dialog));
    } else {
        compression_=new QCheckBox(QCoreApplication::translate("book::MainWindow", "LZW compression (lossless)"),&dialog);
        compression_->setObjectName("tiffCompression");
        compression_->setChecked(initial.tiffCompression==1);
        layout->addWidget(compression_);
    }
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel,&dialog);
    buttons->button(QDialogButtonBox::Cancel)->setIcon(cancelIcon);
    layout->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    dialog.setMinimumWidth(quality_?420:310);
}
FormatSettingsDialog::Values FormatSettingsDialog::values() const {
    return {quality_?quality_->value():initial_.quality,
            compression_?(compression_->isChecked()?1:0):initial_.tiffCompression};
}
}
