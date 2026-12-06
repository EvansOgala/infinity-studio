#include "NewProjectDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFormLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QVBoxLayout>

namespace {
struct Variant {
    const char *label;
    const char *defaultName;
    const char *url;
};

const Variant variants[] = {
    {"KDE Plasma", "infinity-linux", "https://github.com/EvansOgala/infinity-linux.git"},
    {"GNOME", "infinity-linux-gnome", "https://github.com/EvansOgala/infinity-linux-gnome.git"},
};
}

NewProjectDialog::NewProjectDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Clone Infinity Linux project");
    setMinimumWidth(460);

    desktopBox = new QComboBox(this);
    for (const auto &variant : variants)
        desktopBox->addItem(QString::fromUtf8(variant.label));

    nameEdit = new QLineEdit(QString::fromUtf8(variants[0].defaultName), this);
    parentDirectoryEdit = new QLineEdit(QDir::home().filePath("InfinityLinuxProjects"), this);
    auto *browseButton = new QPushButton("Browse…", this);

    auto *destinationRow = new QHBoxLayout;
    destinationRow->addWidget(parentDirectoryEdit, 1);
    destinationRow->addWidget(browseButton);

    auto *form = new QFormLayout;
    form->addRow("Desktop variant", desktopBox);
    form->addRow("Project folder name", nameEdit);
    form->addRow("Create inside", destinationRow);

    auto *description = new QLabel(
        "Infinity Studio will clone the selected official repository into the folder shown below.", this);
    description->setWordWrap(true);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel | QDialogButtonBox::Ok, this);
    buttons->button(QDialogButtonBox::Ok)->setText("Clone project");

    auto *layout = new QVBoxLayout(this);
    layout->addWidget(description);
    layout->addLayout(form);
    layout->addWidget(buttons);

    connect(desktopBox, &QComboBox::currentIndexChanged, this, &NewProjectDialog::updateSuggestedName);
    connect(browseButton, &QPushButton::clicked, this, &NewProjectDialog::browseForParentDirectory);
    connect(buttons, &QDialogButtonBox::accepted, this, &NewProjectDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &NewProjectDialog::reject);
}

QString NewProjectDialog::projectName() const
{
    return nameEdit->text().trimmed();
}

QString NewProjectDialog::desktopEnvironment() const
{
    return desktopBox->currentText();
}

QString NewProjectDialog::destinationPath() const
{
    return QDir(parentDirectoryEdit->text().trimmed()).filePath(projectName());
}

QString NewProjectDialog::remoteUrl() const
{
    const int index = desktopBox->currentIndex();
    return QString::fromUtf8(variants[index < 0 ? 0 : index].url);
}

void NewProjectDialog::browseForParentDirectory()
{
    const QString directory = QFileDialog::getExistingDirectory(
        this, "Choose parent directory", parentDirectoryEdit->text());
    if (!directory.isEmpty())
        parentDirectoryEdit->setText(directory);
}

void NewProjectDialog::updateSuggestedName()
{
    const int index = desktopBox->currentIndex();
    if (index >= 0)
        nameEdit->setText(QString::fromUtf8(variants[index].defaultName));
}

void NewProjectDialog::accept()
{
    const QString name = projectName();
    const QString parentDirectory = parentDirectoryEdit->text().trimmed();

    if (name.isEmpty() || name == "." || name == ".." || name.contains('/') || name.contains('\\')) {
        QMessageBox::warning(this, "Invalid project name", "Enter a folder name without path separators.");
        return;
    }
    if (parentDirectory.isEmpty()) {
        QMessageBox::warning(this, "Choose a location", "Select a parent folder for the project.");
        return;
    }
    if (QDir(destinationPath()).exists()) {
        QMessageBox::warning(this, "Folder already exists", "Choose a different project folder name or location.");
        return;
    }

    QDialog::accept();
}
