// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Settings pages and local, bounded comparison samples.
 */
#include "SettingsDialog.h"
#include "Appearance.h"
#include "LiveImage.h"
#include <QButtonGroup>
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QPixmap>
#include <QPushButton>
#include <QRadioButton>
#include <QSlider>
#include <QSpinBox>
#include <QStackedWidget>
#include <QVBoxLayout>
#include <algorithm>

namespace book {
namespace {
QGroupBox* settingsPanel(QWidget* parent) {
    auto* panel=new QGroupBox(parent);
    panel->setObjectName("settingsPanel");
    return panel;
}
}
// Settings operate on a small immutable source; the same curve is used
// by the acquisition worker on full-resolution rows.
class SettingsDialog::TonePage final : public QWidget {
public:
    TonePage(bool color, ToneSettings settings, const QImage& sample, QWidget* parent)
        : QWidget(parent), color_(color) {
        auto* layout=new QVBoxLayout(this);
        layout->setContentsMargins(0,0,0,0);
        auto* group=settingsPanel(this);
        auto* form=new QFormLayout(group);
        const auto prefix=color?QStringLiteral("color"):QStringLiteral("gray");
        gamma_=new QDoubleSpinBox(group);
        gamma_->setRange(ToneSettings::minGamma/100.0,ToneSettings::maxGamma/100.0);
        gamma_->setDecimals(2);
        gamma_->setSingleStep(0.01);
        gamma_->setValue(settings.gamma/100.0);
        gamma_->setObjectName(prefix+"Gamma");
        gamma_->setToolTip(tr("Adjust midtones; 1.00 leaves them unchanged."));
        auto* gammaSlider=new QSlider(Qt::Horizontal,group);
        gammaSlider->setRange(ToneSettings::minGamma,ToneSettings::maxGamma);
        gammaSlider->setSingleStep(1);
        gammaSlider->setValue(settings.gamma);
        gammaSlider->setAccessibleName(tr("Gamma"));
        connect(gammaSlider,&QSlider::valueChanged,gamma_,[this](int v){gamma_->setValue(v/100.0);});
        connect(gamma_,qOverload<double>(&QDoubleSpinBox::valueChanged),gammaSlider,[gammaSlider](double v){gammaSlider->setValue(qRound(v*100));});
        form->addRow(tr("Gamma"),createSliderRow(gammaSlider,gamma_,group));
        auto addAdjustment=[&](const QString& label,const QString& name,int value,const QString& help){
            auto* field=createSpinBox(-100,100,value,group);
            field->setObjectName(prefix+name);
            field->setToolTip(help);
            auto* slider=new QSlider(Qt::Horizontal,group);
            slider->setRange(-100,100);
            slider->setValue(value);
            slider->setAccessibleName(label);
            connect(slider,&QSlider::valueChanged,field,&QSpinBox::setValue);
            connect(field,qOverload<int>(&QSpinBox::valueChanged),slider,&QSlider::setValue);
            connect(field,qOverload<int>(&QSpinBox::valueChanged),this,[this]{refresh();});
            form->addRow(label,createSliderRow(slider,field,group));
            return field;
        };
        brightness_=addAdjustment(tr("Brightness"),"Brightness",settings.brightness,tr("Lighten or darken the image by a percentage of the full tonal range."));
        contrast_=addAdjustment(tr("Contrast"),"Contrast",settings.contrast,tr("Adjust contrast; -100 flattens tones, +100 applies a midpoint threshold before gamma."));
        if(color) saturation_=addAdjustment(tr("Saturation"),"Saturation",settings.saturation,tr("Adjust color intensity; -100 removes all color."));
        // Keep the slider endpoints aligned even when decimal and integer
        // spin boxes have different natural widths.
        const std::array<QAbstractSpinBox*,4> fields{gamma_,brightness_,contrast_,saturation_};
        int fieldWidth=0;
        for(auto* field:fields) if(field) {
            field->ensurePolished();
            fieldWidth=std::max(fieldWidth,field->sizeHint().width());
        }
        for(auto* field:fields) if(field) field->setFixedWidth(fieldWidth);
        layout->addWidget(group);
        if(!sample.isNull()) {
            source_=sample.convertToFormat(QImage::Format_RGB888);
            if(!color) {
                QImage gray(source_.size(),QImage::Format_Grayscale8);
                if(!gray.isNull()) {
                    // The scanner's grayscale acquisition uses its green channel.
                    for(int y=0;y<gray.height();++y) {
                        const auto* src=source_.constScanLine(y);
                        auto* dst=gray.scanLine(y);
                        for(int x=0;x<gray.width();++x) dst[x]=src[3*x+1];
                    }
                }
                source_=std::move(gray);
            }
        }
        auto* comparison=settingsPanel(this);
        auto* compareLayout=new QVBoxLayout(comparison);
        if(source_.isNull()) {
            auto* hint=new QLabel(tr("Acquire a platen preview to see the effect of these adjustments."),comparison);
            hint->setWordWrap(true);
            compareLayout->addWidget(hint);
        } else {
            auto* views=new QHBoxLayout;
            auto addView=[&](const QString& title,const QString& name){
                auto* column=new QVBoxLayout;
                auto* heading=new QLabel(title,comparison);
                heading->setAlignment(Qt::AlignCenter);
                column->addWidget(heading);
                auto* image=new QLabel(comparison);
                image->setObjectName(prefix+name);
                image->setAlignment(Qt::AlignCenter);
                column->addWidget(image,1);
                views->addLayout(column,1);
                return image;
            };
            auto* original=addView(tr("Original"),"ToneOriginal");
            corrected_=addView(tr("Adjusted"),"ToneAdjusted");
            original->setPixmap(QPixmap::fromImage(source_));
            compareLayout->addLayout(views);
        }
        // Let the comparison fill the page down to the category list.
        layout->addWidget(comparison,1);
        connect(gamma_,qOverload<double>(&QDoubleSpinBox::valueChanged),this,[this]{refresh();});
        refresh();
    }
    ToneSettings values() const {
        return {qRound(gamma_->value()*100),brightness_->value(),contrast_->value(),saturation_?saturation_->value():0};
    }
    void reset() {
        const auto defaults=defaultToneSettings(color_);
        gamma_->setValue(defaults.gamma/100.0);
        brightness_->setValue(defaults.brightness);
        contrast_->setValue(defaults.contrast);
        if(saturation_) saturation_->setValue(defaults.saturation);
    }
private:
    void refresh() {
        if(!corrected_) return;
        corrected_->setPixmap(QPixmap::fromImage(adjustedPreview(source_,values(),color_)));
    }
    bool color_;
    QDoubleSpinBox* gamma_;
    QSpinBox *brightness_, *contrast_, *saturation_=nullptr;
    QImage source_;
    QLabel* corrected_=nullptr;
};

SettingsDialog::SettingsDialog(QDialog& dialog, Values initial, const Preview& preview,
                               bool adaptiveSupported, const QIcon& cancelIcon)
    : adaptiveSupported_(adaptiveSupported), initialAdaptive_(initial.adaptiveThreshold) {
    dialog.setWindowTitle(QCoreApplication::translate("book::MainWindow", "Settings"));
    auto* layout=new QVBoxLayout(&dialog);
    auto* content=new QHBoxLayout;
    auto* categories=new QListWidget(&dialog);
    categories->setObjectName("preferenceCategories");
    categories->setIconSize(QSize(20,20));
    categories->setAccessibleName(QCoreApplication::translate("book::MainWindow", "Settings categories"));
    categories->setSelectionMode(QAbstractItemView::SingleSelection);
    categories->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    categories->setUniformItemSizes(true);
    auto* pages=new QStackedWidget(&dialog);
    pages->setObjectName("preferencePages");
    content->addWidget(categories);
    content->addWidget(pages,1);
    layout->addLayout(content,1);

    QImage sample;
    if(!preview.image.isNull() && !preview.bounds.isEmpty()) {
        const double sx=preview.image.width()/preview.bounds.width(), sy=preview.image.height()/preview.bounds.height();
        const QRectF rect((preview.crop.left()-preview.bounds.left())*sx,(preview.crop.top()-preview.bounds.top())*sy,
                          preview.crop.width()*sx,preview.crop.height()*sy);
        sample=preview.image.copy(rect.toAlignedRect().intersected(preview.image.rect()))
            .scaled(200,220,Qt::KeepAspectRatio,Qt::SmoothTransformation);
    }
    auto* colorPage=colorPage_=new TonePage(true,initial.tones[0],sample,pages);
    auto* grayPage=grayPage_=new TonePage(false,initial.tones[1],sample,pages);
    pages->addWidget(colorPage);
    categories->addItem(new QListWidgetItem(embeddedToolbarIcon("scan-color"),QCoreApplication::translate("book::MainWindow", "Color")));
    pages->addWidget(grayPage);
    categories->addItem(new QListWidgetItem(embeddedToolbarIcon("scan-grayscale"),QCoreApplication::translate("book::MainWindow", "Grayscale")));

    auto* binaryPage=new QWidget(pages);
    auto* binaryLayout=new QVBoxLayout(binaryPage);
    binaryLayout->setContentsMargins(0,0,0,0);
    auto* scan=settingsPanel(binaryPage);
    auto* scanForm=new QFormLayout(scan);
    auto* methodRow=new QWidget(scan);
    auto* methodLayout=new QVBoxLayout(methodRow);
    methodLayout->setContentsMargins(0,0,0,0);
    auto* automatic=automatic_=new QRadioButton(QCoreApplication::translate("book::MainWindow", "Automatic"),methodRow);
    automatic->setObjectName("preferenceThresholdAutomatic");
    auto* manual=new QRadioButton(QCoreApplication::translate("book::MainWindow", "Manual"),methodRow);
    manual->setObjectName("preferenceThresholdManual");
    auto* methods=new QButtonGroup(methodRow);
    methods->addButton(automatic);
    methods->addButton(manual);
    methodLayout->addWidget(automatic);
    methodLayout->addWidget(manual);
    const bool adaptiveEditable=adaptiveSupported;
    automatic->setEnabled(adaptiveEditable);
    if(adaptiveEditable && initial.adaptiveThreshold) automatic->setChecked(true);
    else manual->setChecked(true);
    scanForm->addRow(QCoreApplication::translate("book::MainWindow", "Threshold mode"),methodRow);
    scanForm->labelForField(methodRow)->setObjectName("preferenceThresholdModeLabel");
    auto* threshold=threshold_=createSpinBox(0,255,initial.threshold,scan);
    threshold->setObjectName("preferenceThreshold");
    auto* slider=new QSlider(Qt::Horizontal,scan);
    slider->setObjectName("preferenceThresholdSlider");
    slider->setAccessibleName(QCoreApplication::translate("book::MainWindow", "Threshold"));
    slider->setRange(0,255);
    slider->setValue(initial.threshold);
    QObject::connect(slider,&QSlider::valueChanged,threshold,&QSpinBox::setValue);
    QObject::connect(threshold,qOverload<int>(&QSpinBox::valueChanged),slider,&QSlider::setValue);
    auto* thresholdRow=createSliderRow(slider,threshold,scan);
    scanForm->addRow(QCoreApplication::translate("book::MainWindow", "Threshold"),thresholdRow);
    auto updateThreshold=[=]{
        const bool enabled=manual->isChecked();
        thresholdRow->setEnabled(enabled);
        scanForm->labelForField(thresholdRow)->setEnabled(enabled);
    };
    QObject::connect(manual,&QRadioButton::toggled,&dialog,updateThreshold);
    updateThreshold();
    if(!adaptiveEditable) {
        auto* hint=new QLabel(QCoreApplication::translate("book::MainWindow", "Automatic threshold requires a newer scanner driver."),scan);
        hint->setWordWrap(true);
        scanForm->addRow(hint);
    }
    binaryLayout->addWidget(scan);
    binaryLayout->addStretch();
    pages->addWidget(binaryPage);
    categories->addItem(new QListWidgetItem(embeddedToolbarIcon("scan-black-white"),QCoreApplication::translate("book::MainWindow", "Black and white")));

    // Align all Settings form columns using the actual polished label sizes,
    // not a fixed pixel width that could clip text at another font size.
    const auto forms=pages->findChildren<QFormLayout*>();
    int labelWidth=0;
    for(auto* form:forms) {
        form->setRowWrapPolicy(QFormLayout::DontWrapRows);
        form->setHorizontalSpacing(16);
        form->setLabelAlignment(Qt::AlignLeft);
        for(int row=0;row<form->rowCount();++row) {
            if(auto* item=form->itemAt(row,QFormLayout::LabelRole)) {
                if(auto* label=qobject_cast<QLabel*>(item->widget())) {
                    label->ensurePolished();
                    labelWidth=std::max(labelWidth,label->sizeHint().width());
                }
            }
        }
    }
    for(auto* form:forms) {
        for(int row=0;row<form->rowCount();++row) {
            if(auto* item=form->itemAt(row,QFormLayout::LabelRole)) {
                if(auto* label=qobject_cast<QLabel*>(item->widget()))
                    label->setMinimumWidth(labelWidth);
            }
        }
    }
    categories->setFixedWidth(std::max(160,categories->sizeHintForColumn(0)+24));
    QObject::connect(categories,&QListWidget::currentRowChanged,pages,&QStackedWidget::setCurrentIndex);
    categories->setCurrentRow(0);
    dialog.resize(710,510);
    auto* buttons=new QDialogButtonBox(QDialogButtonBox::Ok|QDialogButtonBox::Cancel|QDialogButtonBox::RestoreDefaults,&dialog);
    // Keep cancellation artwork consistent even if the platform hides dialog button icons.
    buttons->button(QDialogButtonBox::Cancel)->setIcon(cancelIcon);
    layout->addWidget(buttons);
    QObject::connect(buttons,&QDialogButtonBox::accepted,&dialog,&QDialog::accept);
    QObject::connect(buttons,&QDialogButtonBox::rejected,&dialog,&QDialog::reject);
    QObject::connect(buttons->button(QDialogButtonBox::RestoreDefaults),&QPushButton::clicked,&dialog,[=]{
        threshold->setValue(129);
        if(adaptiveEditable) automatic->setChecked(true);
        colorPage->reset();
        grayPage->reset();
    });
}
SettingsDialog::Values SettingsDialog::values() const {
    return {{colorPage_->values(),grayPage_->values()},threshold_->value(),
            adaptiveSupported_?automatic_->isChecked():initialAdaptive_};
}
}
