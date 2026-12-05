// SPDX-FileCopyrightText: 2026 Philippe De Pol
// SPDX-License-Identifier: GPL-3.0-or-later

/** @file
 * @brief Project information, license and links shown in the About dialog.
 */
#include "AboutDialog.h"
#include <QCoreApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QVBoxLayout>
#include <algorithm>

namespace book {
void populateAboutDialog(QDialog* dialog, const QIcon& applicationIcon) {
    // Preserve the translation context of the former MainWindow content.
    dialog->setObjectName("aboutDialog");
    dialog->setWindowTitle(QCoreApplication::translate("book::MainWindow", "About OpticBook 4800 Book Scan"));
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    auto* layout = new QVBoxLayout(dialog);
    layout->setContentsMargins(20, 20, 20, 16);
    layout->setSpacing(12);
    auto* header = new QHBoxLayout;
    auto* icon = new QLabel(dialog);
    icon->setObjectName("aboutIcon");
    icon->setPixmap(applicationIcon.pixmap(QSize(80, 80), dialog->devicePixelRatioF()));
    header->addWidget(icon);
    auto* heading = new QVBoxLayout;
    auto* name = new QLabel(QCoreApplication::translate("book::MainWindow", "OpticBook 4800 Book Scan"), dialog);
    auto font = name->font();
    font.setBold(true);
    font.setPointSizeF(font.pointSizeF() * 1.4);
    name->setFont(font);
    heading->addWidget(name);
    auto* version = new QLabel(QCoreApplication::translate("book::MainWindow", "Version %1").arg(QCoreApplication::applicationVersion()), dialog);
    version->setObjectName("aboutVersion");
    heading->addWidget(version);
    auto* subtitle = new QLabel(QCoreApplication::translate("book::MainWindow", "Free and open-source book scanning software for Linux."), dialog);
    subtitle->setWordWrap(true);
    heading->addWidget(subtitle);
    header->addLayout(heading, 1);
    layout->addLayout(header);

    auto addSection = [&](const QString& title) {
        auto* section = new QVBoxLayout;
        section->setSpacing(4);
        auto* headingLabel = new QLabel(title, dialog);
        headingLabel->setObjectName("aboutSectionTitle");
        auto headingFont = headingLabel->font();
        headingFont.setWeight(QFont::DemiBold);
        headingLabel->setFont(headingFont);
        section->addWidget(headingLabel);
        // Separate headings avoid the group-box title inset in the shared theme.
        auto* group = new QGroupBox(dialog);
        group->setObjectName("aboutSection");
        auto* form = new QFormLayout(group);
        form->setHorizontalSpacing(24);
        form->setVerticalSpacing(6);
        form->setLabelAlignment(Qt::AlignLeft);
        section->addWidget(group);
        layout->addLayout(section);
        return form;
    };
    auto addLink = [&](QFormLayout* form, const QString& label, const QString& text, const QString& url) {
        auto* link = new QLabel(QStringLiteral(R"(<a href="%1" style="color:#286b9f">%2</a>)").arg(url.toHtmlEscaped(), text.toHtmlEscaped()), dialog);
        link->setTextFormat(Qt::RichText);
        link->setTextInteractionFlags(Qt::TextBrowserInteraction);
        link->setOpenExternalLinks(true);
        link->setToolTip(url);
        form->addRow(label, link);
    };
    const auto repository = QStringLiteral("https://github.com/egofree71/opticbook4800-book-scan");
    auto* project = addSection(QCoreApplication::translate("book::MainWindow", "Project"));
    project->addRow(QCoreApplication::translate("book::MainWindow", "Created by"), new QLabel(QStringLiteral("Philippe De Pol"), dialog));
    addLink(project, QCoreApplication::translate("book::MainWindow", "Source code"), QCoreApplication::translate("book::MainWindow", "GitHub"), repository);
    addLink(project, QCoreApplication::translate("book::MainWindow", "License"), QCoreApplication::translate("book::MainWindow", "GNU GPL v3.0 or later"), QStringLiteral("https://www.gnu.org/licenses/gpl-3.0.html"));
    addLink(project, QCoreApplication::translate("book::MainWindow", "Professional profile"), QCoreApplication::translate("book::MainWindow", "LinkedIn"), QStringLiteral("https://www.linkedin.com/in/philippe-de-pol/"));
    const auto contact = QStringLiteral("opticbook4800.linux@gmail.com");
    addLink(project, QCoreApplication::translate("book::MainWindow", "Contact"), contact, QStringLiteral("mailto:") + contact);
    auto* technologies = addSection(QCoreApplication::translate("book::MainWindow", "Technologies and related projects"));
    addLink(technologies, QCoreApplication::translate("book::MainWindow", "User interface"), QCoreApplication::translate("book::MainWindow", "Qt 6"), QStringLiteral("https://www.qt.io/"));
    addLink(technologies, QCoreApplication::translate("book::MainWindow", "Scanner interface"), QCoreApplication::translate("book::MainWindow", "SANE"), QStringLiteral("http://www.sane-project.org/"));
    addLink(technologies, QCoreApplication::translate("book::MainWindow", "Scanner driver"), QCoreApplication::translate("book::MainWindow", "OpticBook 4800 SANE backend"), QStringLiteral("https://github.com/egofree71/opticbook4800-sane"));
    // Both sections share a label column, sized from the actual translated text.
    int labelWidth = 0;
    for (auto* form : {project, technologies}) {
        for (int row = 0; row < form->rowCount(); ++row) {
            auto* label = form->itemAt(row, QFormLayout::LabelRole)->widget();
            labelWidth = std::max(labelWidth, label->sizeHint().width());
        }
    }
    for (auto* form : {project, technologies}) {
        for (int row = 0; row < form->rowCount(); ++row)
            form->itemAt(row, QFormLayout::LabelRole)->widget()->setMinimumWidth(labelWidth);
    }
    auto* copyright = new QLabel(QCoreApplication::translate("book::MainWindow", "Copyright © 2026 Philippe De Pol"), dialog);
    copyright->setObjectName("aboutCopyright");
    layout->addWidget(copyright);
    auto* disclaimer = new QLabel(QCoreApplication::translate("book::MainWindow", "This is an independent project and is not affiliated with or endorsed by Plustek."), dialog);
    disclaimer->setObjectName("aboutDisclaimer");
    disclaimer->setWordWrap(true);
    layout->addWidget(disclaimer);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, dialog);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, dialog, &QDialog::reject);
    const int width = std::max(520, dialog->minimumSizeHint().width());
    dialog->resize(width, layout->totalHeightForWidth(width));
}
}
