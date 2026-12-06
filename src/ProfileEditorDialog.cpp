#include "ProfileEditorDialog.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStringList>
#include <QTabWidget>
#include <QVBoxLayout>

namespace {
const QString managedBegin = "# BEGIN INFINITY STUDIO MANAGED SERVICES";
const QString managedEnd = "# END INFINITY STUDIO MANAGED SERVICES";
const QStringList commonServices = {
    "NetworkManager.service", "bluetooth.service", "cups.service",
    "sshd.service", "sddm.service", "gdm.service"
};

QString readTextFile(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return {};
    return QString::fromUtf8(file.readAll());
}

bool writeTextFile(const QString &path, const QString &text, QString *error)
{
    const QFileInfo original(path);
    const bool hadOriginal = original.exists();
    const QFile::Permissions originalPermissions = original.permissions();
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        *error = QString("Cannot write %1: %2").arg(path, file.errorString());
        return false;
    }
    if (file.write(text.toUtf8()) < 0 || !file.commit()) {
        *error = QString("Cannot save %1: %2").arg(path, file.errorString());
        return false;
    }
    const QFile::Permissions permissions = hadOriginal
        ? originalPermissions
        : (path.endsWith(".sh")
            ? QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner
                | QFile::ReadGroup | QFile::ExeGroup | QFile::ReadOther | QFile::ExeOther
            : QFile::Permissions{});
    if ((hadOriginal || path.endsWith(".sh")) && !QFile::setPermissions(path, permissions)) {
        *error = QString("Saved %1, but could not restore its original permissions.").arg(path);
        return false;
    }
    return true;
}

QString removeDuplicatePackageLines(const QString &text, int *removed)
{
    QSet<QString> seen;
    QStringList cleaned;
    const QStringList lines = text.split('\n');
    *removed = 0;
    for (const QString &line : lines) {
        const QString value = line.trimmed();
        if (value.isEmpty() || value.startsWith('#')) {
            cleaned << line;
            continue;
        }
        if (seen.contains(value)) {
            ++*removed;
            continue;
        }
        seen.insert(value);
        cleaned << line;
    }
    return cleaned.join('\n');
}

int duplicatePackageCount(const QString &text)
{
    int removed = 0;
    removeDuplicatePackageLines(text, &removed);
    return removed;
}

bool createBackup(const QString &path, QStringList *backups, QString *error)
{
    if (!QFileInfo::exists(path))
        return true;
    QFile source(path);
    QString backupPath = path + ".bak";
    for (int suffix = 1; QFileInfo::exists(backupPath); ++suffix)
        backupPath = path + QString(".bak.%1").arg(suffix);
    if (!source.copy(backupPath)) {
        *error = QString("Could not create a backup of %1: %2").arg(path, source.errorString());
        return false;
    }
    backups->append(backupPath);
    return true;
}
}

ProfileEditorDialog::ProfileEditorDialog(const QString &rootPath, QWidget *parent)
    : QDialog(parent),
      projectPath(rootPath),
      packagesEdit(new QPlainTextEdit(this)),
      pacmanEdit(new QPlainTextEdit(this)),
      tabs(new QTabWidget(this))
{
    setWindowTitle("ISO profile editor");
    resize(850, 640);

    const QString packagesPath = QDir(projectPath).filePath("packages.x86_64");
    const QString pacmanPath = QDir(projectPath).filePath("pacman.conf");
    packagesEdit->setPlainText(readTextFile(packagesPath));
    pacmanEdit->setPlainText(readTextFile(pacmanPath));
    scriptText = readTextFile(scriptPath());

    auto *packagesPage = new QWidget(tabs);
    auto *packagesLayout = new QVBoxLayout(packagesPage);
    auto *packagesHelp = new QLabel(
        "One package per line. Keep comments beginning with #. Add packages available in the profile's configured repositories.", packagesPage);
    packagesHelp->setWordWrap(true);
    auto *packageTools = new QHBoxLayout;
    auto *packageSummary = new QLabel(packagesPage);
    auto *removeDuplicatesButton = new QPushButton("Remove duplicates", packagesPage);
    packageTools->addWidget(packageSummary);
    packageTools->addStretch();
    packageTools->addWidget(removeDuplicatesButton);
    const auto updatePackageSummary = [this, packageSummary, removeDuplicatesButton] {
        const int duplicates = duplicatePackageCount(packagesEdit->toPlainText());
        int entries = 0;
        for (const QString &line : packagesEdit->toPlainText().split('\n')) {
            const QString value = line.trimmed();
            if (!value.isEmpty() && !value.startsWith('#'))
                ++entries;
        }
        packageSummary->setText(QString("%1 entries · %2 duplicate(s)")
            .arg(entries).arg(duplicates));
        removeDuplicatesButton->setEnabled(duplicates > 0);
    };
    connect(packagesEdit, &QPlainTextEdit::textChanged, this, updatePackageSummary);
    connect(removeDuplicatesButton, &QPushButton::clicked, this, [this, packageSummary, updatePackageSummary] {
        int removed = 0;
        const QString cleaned = removeDuplicatePackageLines(packagesEdit->toPlainText(), &removed);
        removedPackageDuplicates += removed;
        packagesEdit->setPlainText(cleaned);
        updatePackageSummary();
        packageSummary->setText(QString("Removed %1 duplicate entr%2; kept the first occurrence.")
            .arg(removed).arg(removed == 1 ? "y" : "ies"));
    });
    packagesLayout->addWidget(packagesHelp);
    packagesLayout->addLayout(packageTools);
    packagesLayout->addWidget(packagesEdit, 1);
    updatePackageSummary();
    tabs->addTab(packagesPage, "Packages");

    auto *pacmanPage = new QWidget(tabs);
    auto *pacmanLayout = new QVBoxLayout(pacmanPage);
    auto *pacmanHelp = new QLabel(
        "Edit repository sections and options. Use Validate before saving to catch duplicate sections or missing options.", pacmanPage);
    pacmanHelp->setWordWrap(true);
    pacmanLayout->addWidget(pacmanHelp);
    pacmanLayout->addWidget(pacmanEdit, 1);
    tabs->addTab(pacmanPage, "Pacman config");

    auto *customPage = new QWidget(tabs);
    auto *customLayout = new QVBoxLayout(customPage);
    auto *customHelp = new QLabel(
        "Choose common system services without writing Bash. Studio writes only its marked section and preserves the rest of your script. Existing manual commands remain untouched.", customPage);
    customHelp->setWordWrap(true);
    customLayout->addWidget(customHelp);

    const QRegularExpression enabledService(
        R"(systemctl\s+enable(?:\s+--now)?\s+([A-Za-z0-9_.@-]+))");
    QSet<QString> alreadyEnabled;
    auto matches = enabledService.globalMatch(scriptText);
    while (matches.hasNext())
        alreadyEnabled.insert(matches.next().captured(1));

    auto *servicesBox = new QWidget(customPage);
    auto *servicesLayout = new QVBoxLayout(servicesBox);
    servicesLayout->setContentsMargins(0, 0, 0, 0);
    for (const QString &service : commonServices) {
        auto *check = new QCheckBox(service, servicesBox);
        check->setChecked(alreadyEnabled.contains(service) || alreadyEnabled.contains(service.chopped(8)));
        if (check->isChecked())
            check->setToolTip("This service is already enabled by the current script.");
        serviceChecks.append(check);
        servicesLayout->addWidget(check);
    }
    auto *addServiceButton = new QPushButton("Add another service…", servicesBox);
    connect(addServiceButton, &QPushButton::clicked, this, [this, servicesBox] {
        bool accepted = false;
        const QString service = QInputDialog::getText(this, "Add service", "Systemd service name:",
            QLineEdit::Normal, {}, &accepted).trimmed();
        if (!accepted || service.isEmpty())
            return;
        static const QRegularExpression safeName(R"(^[A-Za-z0-9_.@-]+(?:\.service)?$)");
        if (!safeName.match(service).hasMatch()) {
            QMessageBox::warning(this, "Invalid service name",
                "Use letters, numbers, dots, underscores, @, or hyphens.");
            return;
        }
        const QString normalized = service.endsWith(".service") ? service : service + ".service";
        for (auto *existing : serviceChecks) {
            if (existing->text() == normalized) {
                existing->setChecked(true);
                return;
            }
        }
        auto *check = new QCheckBox(normalized, servicesBox);
        check->setChecked(true);
        serviceChecks.append(check);
        qobject_cast<QVBoxLayout *>(servicesBox->layout())->insertWidget(serviceChecks.size() - 1, check);
    });
    servicesLayout->addWidget(addServiceButton);
    customLayout->addWidget(servicesBox);

    auto *advancedButton = new QPushButton("Edit raw Bash script (Advanced)…", customPage);
    connect(advancedButton, &QPushButton::clicked, this, [this] {
        QDialog editor(this);
        editor.setWindowTitle("Advanced Bash script editor");
        editor.resize(900, 650);
        auto *layout = new QVBoxLayout(&editor);
        auto *warning = new QLabel(
            "This script runs as root during image creation. Review every command before saving.", &editor);
        warning->setWordWrap(true);
        auto *source = new QPlainTextEdit(&editor);
        source->setLineWrapMode(QPlainTextEdit::NoWrap);
        source->setPlainText(scriptText);
        auto *buttonRow = new QHBoxLayout;
        auto *validateButton = new QPushButton("Check Bash syntax", &editor);
        auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel | QDialogButtonBox::Save, &editor);
        buttonRow->addWidget(validateButton);
        buttonRow->addStretch();
        buttonRow->addWidget(buttons);
        layout->addWidget(warning);
        layout->addWidget(source, 1);
        layout->addLayout(buttonRow);
        connect(validateButton, &QPushButton::clicked, &editor, [this, source, &editor] {
            QString error;
            if (validateBash(source->toPlainText(), &error))
                QMessageBox::information(&editor, "Bash syntax is valid", "bash -n found no syntax errors.");
            else
                QMessageBox::warning(&editor, "Bash syntax check failed", error);
        });
        connect(buttons, &QDialogButtonBox::rejected, &editor, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, &editor, [&editor, source, this] {
            QString error;
            if (!validateBash(source->toPlainText(), &error)) {
                QMessageBox::warning(&editor, "Bash syntax check failed", error);
                return;
            }
            scriptText = source->toPlainText();
            editor.accept();
        });
        editor.exec();
    });
    customLayout->addWidget(advancedButton, 0, Qt::AlignLeft);
    customLayout->addStretch();
    tabs->addTab(customPage, "Guided customization");

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel | QDialogButtonBox::Save, this);
    buttons->button(QDialogButtonBox::Save)->setText("Validate and save");
    auto *layout = new QVBoxLayout(this);
    layout->addWidget(tabs, 1);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if (saveChanges()) {
            QString message = QString("Profile changes saved. Removed %1 duplicate package entr%2.")
                .arg(removedPackageDuplicates)
                .arg(removedPackageDuplicates == 1 ? "y" : "ies");
            if (createdBackups.isEmpty())
                message += "\nNo files needed backups.";
            else
                message += "\nBackups: " + createdBackups.join(", ");
            QMessageBox::information(this, "Profile saved", message);
            accept();
        }
    });
}

QString ProfileEditorDialog::scriptPath() const
{
    const QString rootScript = QDir(projectPath).filePath("customize_airootfs.sh");
    if (QFileInfo::exists(rootScript))
        return rootScript;
    const QString nestedScript = QDir(projectPath).filePath("airootfs/root/customize_airootfs.sh");
    if (QFileInfo::exists(nestedScript))
        return nestedScript;
    return rootScript;
}

QStringList ProfileEditorDialog::validateProject(const QString &rootPath)
{
    QStringList issues;
    const QString packagesPath = QDir(rootPath).filePath("packages.x86_64");
    const QString pacmanPath = QDir(rootPath).filePath("pacman.conf");
    const QString profilePath = QDir(rootPath).filePath("profiledef.sh");
    const QString buildPath = QDir(rootPath).filePath("steps.sh");
    QString customizationPath = QDir(rootPath).filePath("customize_airootfs.sh");
    if (!QFileInfo::exists(customizationPath))
        customizationPath = QDir(rootPath).filePath("airootfs/root/customize_airootfs.sh");

    const auto requireFile = [&issues](const QString &path) {
        if (!QFileInfo(path).isFile())
            issues << QString("Missing required profile file: %1").arg(QFileInfo(path).fileName());
    };
    requireFile(packagesPath);
    requireFile(pacmanPath);
    requireFile(profilePath);
    requireFile(buildPath);
    requireFile(customizationPath);

    if (QFileInfo(packagesPath).isFile()) {
        QString error;
        if (!validatePackages(readTextFile(packagesPath), &error))
            issues << error;
    }
    if (QFileInfo(pacmanPath).isFile()) {
        QString error;
        if (!validatePacmanConfig(readTextFile(pacmanPath), &error))
            issues << error;
    }

    for (const QString &path : {profilePath, buildPath, customizationPath}) {
        if (!QFileInfo(path).isFile())
            continue;
        QString error;
        if (!validateBash(readTextFile(path), &error))
            issues << QString("%1: %2").arg(QFileInfo(path).fileName(), error);
    }
    return issues;
}

bool ProfileEditorDialog::removeDuplicatePackageEntries(const QString &rootPath, int *removed,
    QString *backupPath, QString *error)
{
    const QString path = QDir(rootPath).filePath("packages.x86_64");
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        *error = QString("Cannot read %1: %2").arg(path, file.errorString());
        return false;
    }
    int duplicateCount = 0;
    const QString original = QString::fromUtf8(file.readAll());
    const QString cleaned = removeDuplicatePackageLines(original, &duplicateCount);
    *removed = duplicateCount;
    backupPath->clear();
    if (duplicateCount == 0)
        return true;
    QStringList backups;
    if (!createBackup(path, &backups, error))
        return false;
    if (!writeTextFile(path, cleaned, error))
        return false;
    if (!backups.isEmpty())
        *backupPath = backups.first();
    return true;
}

bool ProfileEditorDialog::validateBash(const QString &script, QString *error)
{
    QProcess parser;
    parser.start("bash", {"-n"});
    if (!parser.waitForStarted(3000)) {
        *error = "Could not start bash. Install Bash to validate this script.";
        return false;
    }
    parser.write(script.toUtf8());
    parser.closeWriteChannel();
    if (!parser.waitForFinished(5000)) {
        parser.kill();
        parser.waitForFinished();
        *error = "Bash syntax validation timed out.";
        return false;
    }
    if (parser.exitStatus() != QProcess::NormalExit || parser.exitCode() != 0) {
        *error = QString::fromLocal8Bit(parser.readAllStandardError()).trimmed();
        if (error->isEmpty())
            *error = "Bash reported a syntax error.";
        return false;
    }
    return true;
}

bool ProfileEditorDialog::validatePackages(const QString &text, QString *error)
{
    static const QRegularExpression validPackage(R"(^[A-Za-z0-9@._+:-]+$)");
    QSet<QString> seen;
    const QStringList lines = text.split('\n');
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QString value = lines.at(i).trimmed();
        if (value.isEmpty() || value.startsWith('#'))
            continue;
        if (!validPackage.match(value).hasMatch()) {
            *error = QString("packages.x86_64 line %1 is not a package name: %2")
                .arg(i + 1).arg(value);
            return false;
        }
        if (seen.contains(value)) {
            *error = QString("packages.x86_64 contains %1 more than once.").arg(value);
            return false;
        }
        seen.insert(value);
    }
    return true;
}

bool ProfileEditorDialog::validatePacmanConfig(const QString &text, QString *error)
{
    static const QRegularExpression sectionPattern(R"(^\s*\[([^\]]+)\]\s*(?:#.*)?$)");
    QSet<QString> seen;
    bool hasOptions = false;
    const QStringList lines = text.split('\n');
    for (qsizetype i = 0; i < lines.size(); ++i) {
        const QString trimmed = lines.at(i).trimmed();
        if (trimmed.isEmpty() || trimmed.startsWith('#'))
            continue;
        const auto match = sectionPattern.match(lines.at(i));
        if (trimmed.startsWith('[') && !match.hasMatch()) {
            *error = QString("pacman.conf line %1 has a malformed section header.").arg(i + 1);
            return false;
        }
        if (match.hasMatch()) {
            const QString section = match.captured(1).trimmed();
            if (seen.contains(section)) {
                *error = QString("pacman.conf has duplicate [%1] sections.").arg(section);
                return false;
            }
            seen.insert(section);
            hasOptions = hasOptions || section.compare("options", Qt::CaseInsensitive) == 0;
        }
    }
    if (!hasOptions) {
        *error = "pacman.conf is missing its [options] section.";
        return false;
    }
    return true;
}

bool ProfileEditorDialog::updateGuidedServices()
{
    const int begin = scriptText.indexOf(managedBegin);
    const int end = scriptText.indexOf(managedEnd);
    if ((begin >= 0) != (end >= 0) || (begin >= 0 && end < begin)) {
        QMessageBox::warning(this, "Managed section is incomplete",
            "The script has an unmatched Infinity Studio service marker. Repair it in the advanced editor first.");
        return false;
    }

    QString unmarkedScript = scriptText;
    if (begin >= 0)
        unmarkedScript.remove(begin, end + managedEnd.size() - begin);
    static const QRegularExpression servicePattern(
        R"(systemctl\s+enable(?:\s+--now)?\s+([A-Za-z0-9_.@-]+))");
    QSet<QString> manuallyEnabled;
    auto existing = servicePattern.globalMatch(unmarkedScript);
    while (existing.hasNext())
        manuallyEnabled.insert(existing.next().captured(1));

    QStringList commands;
    commands << managedBegin;
    for (const auto *check : serviceChecks) {
        const QString service = check->text();
        const QString serviceName = service.endsWith(".service") ? service.chopped(8) : service;
        if (check->isChecked() && !manuallyEnabled.contains(service)
            && !manuallyEnabled.contains(serviceName))
            commands << QString("systemctl enable %1").arg(service);
    }
    commands << managedEnd;
    const QString section = commands.join('\n');

    if (begin >= 0) {
        scriptText.replace(begin, end + managedEnd.size() - begin, section);
    } else {
        if (!scriptText.isEmpty() && !scriptText.endsWith('\n'))
            scriptText += '\n';
        scriptText += "\n" + section + "\n";
    }
    return true;
}

bool ProfileEditorDialog::saveChanges()
{
    QString error;
    int removedDuplicates = 0;
    const QString normalizedPackages = removeDuplicatePackageLines(packagesEdit->toPlainText(), &removedDuplicates);
    removedPackageDuplicates += removedDuplicates;
    if (removedDuplicates > 0)
        packagesEdit->setPlainText(normalizedPackages);
    if (!validatePackages(normalizedPackages, &error)) {
        tabs->setCurrentIndex(0);
        QMessageBox::warning(this, "Package list needs attention", error);
        return false;
    }
    if (!validatePacmanConfig(pacmanEdit->toPlainText(), &error)) {
        tabs->setCurrentIndex(1);
        QMessageBox::warning(this, "Pacman config needs attention", error);
        return false;
    }
    if (!updateGuidedServices()) {
        tabs->setCurrentIndex(2);
        return false;
    }
    if (!validateBash(scriptText, &error)) {
        tabs->setCurrentIndex(2);
        QMessageBox::warning(this, "Customization script needs attention", error);
        return false;
    }

    const QString packagesPath = QDir(projectPath).filePath("packages.x86_64");
    const QString pacmanPath = QDir(projectPath).filePath("pacman.conf");
    const QVector<QPair<QString, QString>> proposed = {
        {packagesPath, normalizedPackages},
        {pacmanPath, pacmanEdit->toPlainText()},
        {scriptPath(), scriptText}
    };
    QVector<QPair<QString, QString>> changed;
    QStringList backups;
    createdBackups.clear();
    for (const auto &[path, contents] : proposed) {
        QFile existing(path);
        if (existing.exists()) {
            if (!existing.open(QIODevice::ReadOnly | QIODevice::Text)) {
                QMessageBox::critical(this, "Could not read profile", existing.errorString());
                return false;
            }
            if (QString::fromUtf8(existing.readAll()) == contents)
                continue;
        }
        changed.append({path, contents});
    }
    for (const auto &[path, contents] : changed) {
        Q_UNUSED(contents);
        if (!createBackup(path, &backups, &error)) {
            QMessageBox::critical(this, "Could not create a backup", error);
            return false;
        }
    }
    createdBackups = backups;
    for (const auto &[path, contents] : changed) {
        if (!writeTextFile(path, contents, &error)) {
            QMessageBox::critical(this, "Could not save profile", error);
            return false;
        }
    }
    if (!error.isEmpty()) {
        QMessageBox::critical(this, "Could not save profile", error);
        return false;
    }
    return true;
}
