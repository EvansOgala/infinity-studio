#include "ProjectPage.h"
#include "ProfileEditorDialog.h"

#include <QDir>
#include <QDesktopServices>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QUrl>
#include <QVBoxLayout>

ProjectPage::ProjectPage(QWidget *parent)
    : QWidget(parent)
{
    fileLayout = new QVBoxLayout;
    fileLayout->setSpacing(8);

    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 24, 28, 24);
    layout->setSpacing(14);
    layout->addLayout(fileLayout);
    layout->addStretch();
}

void ProjectPage::setProject(const Project &newProject)
{
    project = newProject;
    while (auto *item = fileLayout->takeAt(0)) {
        if (item->widget())
            item->widget()->deleteLater();
        delete item;
    }

    auto *title = new QLabel(project.name, this);
    title->setStyleSheet("font-size: 26px; font-weight: 700;");
    fileLayout->addWidget(title);

    auto *subtitle = new QLabel(project.path, this);
    subtitle->setTextInteractionFlags(Qt::TextSelectableByMouse);
    subtitle->setWordWrap(true);
    fileLayout->addWidget(subtitle);

    auto *folderButton = new QPushButton("Show project folder", this);
    connect(folderButton, &QPushButton::clicked, this, [this] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(project.path));
    });
    fileLayout->addWidget(folderButton, 0, Qt::AlignLeft);

    auto *actionRow = new QHBoxLayout;
    auto *editButton = new QPushButton("Edit ISO profile…", this);
    auto *validateButton = new QPushButton("Validate profile", this);
    auto *buildButton = new QPushButton("Build ISO…", this);
    buildButton->setEnabled(QFileInfo(QDir(project.path).filePath("steps.sh")).isFile());
    actionRow->addWidget(editButton);
    actionRow->addWidget(validateButton);
    actionRow->addWidget(buildButton);
    actionRow->addStretch();
    fileLayout->addLayout(actionRow);
    connect(editButton, &QPushButton::clicked, this, [this] {
        ProfileEditorDialog editor(project.path, this);
        editor.exec();
    });
    connect(validateButton, &QPushButton::clicked, this, [this] {
        int removed = 0;
        QString backupPath;
        QString error;
        if (!ProfileEditorDialog::removeDuplicatePackageEntries(project.path, &removed, &backupPath, &error)) {
            QMessageBox::critical(this, "Could not clean package list", error);
            return;
        }
        const QStringList issues = ProfileEditorDialog::validateProject(project.path);
        if (issues.isEmpty()) {
            QString message = "Package entries, pacman sections, profile Bash syntax, and build script syntax passed checks.";
            if (removed > 0)
                message += QString("\n\nRemoved %1 duplicate package entries. Backup: %2")
                    .arg(removed).arg(backupPath);
            QMessageBox::information(this, "Profile looks valid",
                message);
        } else {
            QString message = issues.join('\n');
            if (removed > 0)
                message += QString("\n\nRemoved %1 duplicate package entries. Backup: %2")
                    .arg(removed).arg(backupPath);
            QMessageBox::warning(this, "Profile needs attention", message);
        }
    });
    connect(buildButton, &QPushButton::clicked, this, [this] {
        emit buildRequested(project.path);
    });

    auto *section = new QLabel("ISO profile files", this);
    section->setStyleSheet("font-size: 18px; font-weight: 600; margin-top: 10px;");
    fileLayout->addWidget(section);
    rebuildFileList();

    auto *buildHint = new QLabel(
        "Use the profile editor for package and pacman settings, guided service setup, and advanced Bash editing. "
        "Build runs the repository's steps.sh after administrator review.", this);
    buildHint->setWordWrap(true);
    buildHint->setStyleSheet("color: palette(mid); margin-top: 8px;");
    fileLayout->addWidget(buildHint);
}

void ProjectPage::rebuildFileList()
{
    struct Candidate { const char *label; const char *relativePath; };
    const Candidate candidates[] = {
        {"Profile definition", "profiledef.sh"},
        {"Package list", "packages.x86_64"},
        {"Pacman configuration", "pacman.conf"},
        {"Root customization script", "customize_airootfs.sh"},
        {"Root customization script", "airootfs/root/customize_airootfs.sh"},
        {"Build script", "steps.sh"},
        {"README", "README.md"},
    };

    for (const auto &candidate : candidates) {
        const QString filePath = QDir(project.path).filePath(QString::fromUtf8(candidate.relativePath));
        if (!QFileInfo(filePath).isFile())
            continue;
        auto *button = new QPushButton(QString::fromUtf8(candidate.label), this);
        button->setToolTip(filePath);
        connect(button, &QPushButton::clicked, this, [filePath] {
            QDesktopServices::openUrl(QUrl::fromLocalFile(filePath));
        });
        fileLayout->addWidget(button, 0, Qt::AlignLeft);
    }

    const QStringList hookPaths = {
        QDir(project.path).filePath("etc/pacman.d/hooks"),
        QDir(project.path).filePath("airootfs/etc/pacman.d/hooks")
    };
    for (const QString &hooksPath : hookPaths) {
        if (!QDir(hooksPath).exists())
            continue;
        auto *button = new QPushButton("Pacman hooks folder", this);
        button->setToolTip(hooksPath);
        connect(button, &QPushButton::clicked, this, [hooksPath] {
            QDesktopServices::openUrl(QUrl::fromLocalFile(hooksPath));
        });
        fileLayout->addWidget(button, 0, Qt::AlignLeft);
    }
}
