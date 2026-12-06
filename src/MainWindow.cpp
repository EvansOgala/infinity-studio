#include "MainWindow.h"

#include "DashboardPage.h"
#include "NewProjectDialog.h"
#include "Project.h"
#include "ProjectPage.h"
#include "ProfileEditorDialog.h"

#include <QDir>
#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDesktopServices>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QProgressDialog>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QSettings>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>
#include <QUrl>
#include <QTextCursor>

#include <algorithm>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      gitProcess(new QProcess(this)),
      buildProcess(new QProcess(this)),
      cloneProgress(nullptr),
      buildLogDialog(nullptr),
      buildLog(nullptr),
      buildCloseButton(nullptr)
{
    setWindowTitle("Infinity Studio");
    resize(1100, 720);

    auto *central = new QWidget(this);
    auto *layout = new QHBoxLayout(central);
    layout->setContentsMargins(8, 8, 8, 8);

    sidebar = new QListWidget(central);
    sidebar->setFixedWidth(190);
    sidebar->addItem("Projects");
    sidebar->addItem("ISO profile");

    stack = new QStackedWidget(central);
    dashboard = new DashboardPage(stack);
    projectPage = new ProjectPage(stack);
    stack->addWidget(dashboard);
    stack->addWidget(projectPage);

    layout->addWidget(sidebar);
    layout->addWidget(stack, 1);
    setCentralWidget(central);

    connect(sidebar, &QListWidget::currentRowChanged, stack, &QStackedWidget::setCurrentIndex);
    connect(dashboard, &DashboardPage::newProjectRequested, this, &MainWindow::startClone);
    connect(dashboard, &DashboardPage::openProjectRequested, this, &MainWindow::openExistingProject);
    connect(dashboard, &DashboardPage::projectSelected, this, &MainWindow::openProject);
    connect(projectPage, &ProjectPage::buildRequested, this, &MainWindow::runBuild);
    const auto updateCloneOutput = [this] {
        cloneOutput += QString::fromLocal8Bit(gitProcess->readAllStandardOutput());
        cloneOutput += QString::fromLocal8Bit(gitProcess->readAllStandardError());
        if (cloneProgress) {
            const QString visibleOutput = cloneOutput.right(500).trimmed();
            cloneProgress->setLabelText(QString("Cloning %1…\n%2")
                .arg(cloningName, visibleOutput));
        }
    };
    connect(gitProcess, &QProcess::readyReadStandardOutput, this, updateCloneOutput);
    connect(gitProcess, &QProcess::readyReadStandardError, this, updateCloneOutput);
    connect(gitProcess, &QProcess::finished, this, [this](int exitCode, QProcess::ExitStatus status) {
        if (cloneProgress) {
            cloneProgress->reset();
            cloneProgress->deleteLater();
            cloneProgress = nullptr;
        }

        cloneOutput += QString::fromLocal8Bit(gitProcess->readAll());
        if (gitProcess->property("cancelled").toBool()) {
            QMessageBox::information(this, "Clone cancelled",
                "Git stopped cloning. Any partial folder was left in place so you can inspect or remove it.");
        } else if (status == QProcess::NormalExit && exitCode == 0) {
            rememberProject(cloningPath);
            openProject(cloningPath);
            statusBar()->showMessage("Project cloned successfully", 5000);
        } else {
            QMessageBox::critical(this, "Clone failed",
                QString("Could not clone the repository.\n\n%1\n\n%2")
                    .arg(gitProcess->errorString(), cloneOutput.trimmed()));
        }
        gitProcess->setProperty("cancelled", false);
    });
    connect(buildProcess, &QProcess::readyReadStandardOutput, this, &MainWindow::appendBuildOutput);
    connect(buildProcess, &QProcess::finished, this, &MainWindow::finishBuild);
    connect(buildProcess, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            if (buildLog)
                buildLog->appendPlainText("Could not start pkexec. Install PolicyKit and an authentication agent.");
            if (buildCloseButton)
                buildCloseButton->setEnabled(true);
            statusBar()->showMessage("Could not start the privileged build", 8000);
        }
    });

    refreshRecentProjects();
    sidebar->setCurrentRow(0);
}

void MainWindow::refreshRecentProjects()
{
    QSettings settings;
    QStringList paths = settings.value("projects/recent").toStringList();
    paths.erase(std::remove_if(paths.begin(), paths.end(), [this](const QString &path) {
        return !QDir(path).exists();
    }), paths.end());
    settings.setValue("projects/recent", paths);
    dashboard->setRecentProjects(paths);
}

bool MainWindow::isIsoProfile(const QString &path) const
{
    const QDir root(path);
    return root.exists("profiledef.sh") || root.exists("packages.x86_64") || root.exists("steps.sh");
}

void MainWindow::openExistingProject()
{
    const QString path = QFileDialog::getExistingDirectory(this, "Open ISO profile");
    if (path.isEmpty())
        return;
    if (!isIsoProfile(path)) {
        QMessageBox::warning(this, "Not an ISO profile",
            "This folder does not contain profiledef.sh, packages.x86_64, or steps.sh.");
        return;
    }
    rememberProject(path);
    openProject(path);
}

void MainWindow::startClone()
{
    if (gitProcess->state() != QProcess::NotRunning)
        return;

    NewProjectDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted)
        return;

    cloningPath = QDir::cleanPath(dialog.destinationPath());
    cloningName = dialog.projectName();
    cloningDesktop = dialog.desktopEnvironment();
    cloningUrl = dialog.remoteUrl();

    const QString parentPath = QFileInfo(cloningPath).absolutePath();
    if (!QDir().mkpath(parentPath)) {
        QMessageBox::critical(this, "Cannot create folder", "Infinity Studio could not create the selected parent folder.");
        return;
    }

    gitProcess->setProperty("cancelled", false);
    cloneOutput.clear();
    gitProcess->setProcessChannelMode(QProcess::SeparateChannels);
    cloneProgress = new QProgressDialog(QString("Cloning %1…").arg(cloningName), "Cancel", 0, 0, this);
    cloneProgress->setWindowTitle("Clone Infinity Linux project");
    cloneProgress->setWindowModality(Qt::WindowModal);
    cloneProgress->setMinimumDuration(0);
    connect(cloneProgress, &QProgressDialog::canceled, this, [this] {
        if (gitProcess->state() != QProcess::NotRunning) {
            gitProcess->setProperty("cancelled", true);
            gitProcess->terminate();
            QTimer::singleShot(1500, gitProcess, [this] {
                if (gitProcess->state() != QProcess::NotRunning)
                    gitProcess->kill();
            });
        }
    });
    gitProcess->start("git", {"clone", "--progress", "--", cloningUrl, cloningPath});
    if (!gitProcess->waitForStarted(3000)) {
        cloneProgress->reset();
        cloneProgress->deleteLater();
        cloneProgress = nullptr;
        QMessageBox::critical(this, "Git is unavailable", "Could not start git. Install Git and try again.");
    }
}

void MainWindow::openProject(const QString &path)
{
    if (!QDir(path).exists())
        return;

    Project project;
    project.path = QDir(path).absolutePath();
    project.name = QFileInfo(project.path).fileName();
    project.desktop = project.name.contains("gnome", Qt::CaseInsensitive) ? "GNOME" : "KDE Plasma";
    projectPage->setProject(project);
    sidebar->setCurrentRow(1);
}

void MainWindow::rememberProject(const QString &path)
{
    QSettings settings;
    QStringList paths = settings.value("projects/recent").toStringList();
    const QString normalized = QDir(path).absolutePath();
    paths.removeAll(normalized);
    paths.prepend(normalized);
    while (paths.size() > 12)
        paths.removeLast();
    settings.setValue("projects/recent", paths);
    dashboard->setRecentProjects(paths);
}

void MainWindow::runBuild(const QString &path)
{
    if (buildProcess->state() != QProcess::NotRunning) {
        if (buildLogDialog)
            buildLogDialog->show();
        return;
    }

    const QString scriptPath = QDir(path).filePath("steps.sh");
    if (!QFileInfo(scriptPath).isFile()) {
        QMessageBox::warning(this, "Build script not found", "This profile does not contain steps.sh.");
        return;
    }
    int removedPackages = 0;
    QString packageBackup;
    QString packageCleanupError;
    if (!ProfileEditorDialog::removeDuplicatePackageEntries(path, &removedPackages,
            &packageBackup, &packageCleanupError)) {
        QMessageBox::critical(this, "Could not clean package list", packageCleanupError);
        return;
    }
    if (removedPackages > 0) {
        QMessageBox::information(this, "Duplicate packages removed",
            QString("Removed %1 duplicate package entries before the build. A backup is at:\n%2")
                .arg(removedPackages).arg(packageBackup));
    }
    const QStringList profileIssues = ProfileEditorDialog::validateProject(path);
    if (!profileIssues.isEmpty()) {
        QMessageBox::warning(this, "Profile validation failed",
            "Fix these profile issues before starting the build:\n\n" + profileIssues.join('\n'));
        return;
    }
    const QString pkexecPath = QStandardPaths::findExecutable("pkexec");
    if (pkexecPath.isEmpty()) {
        QMessageBox::warning(this, "PolicyKit is unavailable",
            "Install PolicyKit and a desktop authentication agent to run the build with administrator privileges. "
            "You can also review steps.sh and run it manually from a terminal.");
        return;
    }

    QDialog confirmation(this);
    confirmation.setWindowTitle("Review administrator build");
    confirmation.setMinimumWidth(520);
    auto *layout = new QVBoxLayout(&confirmation);
    auto *description = new QLabel(
        "Infinity Studio will launch this profile's existing steps.sh as administrator. "
        "That script can install system packages and modify or remove files on the host or inside the profile. "
        "Its exact actions depend on the repository, and Studio does not rewrite the script.", &confirmation);
    description->setWordWrap(true);
    auto *reviewButton = new QPushButton("Review steps.sh", &confirmation);
    auto *acknowledge = new QCheckBox("I reviewed the script and want to run it as administrator.", &confirmation);
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel | QDialogButtonBox::Ok, &confirmation);
    buttons->button(QDialogButtonBox::Ok)->setText("Run build as administrator");
    buttons->button(QDialogButtonBox::Ok)->setEnabled(false);
    layout->addWidget(description);
    layout->addWidget(reviewButton, 0, Qt::AlignLeft);
    layout->addWidget(acknowledge);
    layout->addWidget(buttons);
    connect(reviewButton, &QPushButton::clicked, &confirmation, [scriptPath] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(scriptPath));
    });
    connect(acknowledge, &QCheckBox::toggled, buttons->button(QDialogButtonBox::Ok), &QPushButton::setEnabled);
    connect(buttons, &QDialogButtonBox::accepted, &confirmation, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &confirmation, &QDialog::reject);
    if (confirmation.exec() != QDialog::Accepted)
        return;

    if (!buildLogDialog) {
        buildLogDialog = new QDialog(this);
        buildLogDialog->setAttribute(Qt::WA_DeleteOnClose, false);
        buildLogDialog->resize(760, 480);
        buildLogDialog->setWindowTitle("Infinity Linux ISO build");
        buildLog = new QPlainTextEdit(buildLogDialog);
        buildLog->setReadOnly(true);
        buildLog->setLineWrapMode(QPlainTextEdit::NoWrap);
        auto *logLayout = new QVBoxLayout(buildLogDialog);
        logLayout->addWidget(new QLabel("Build output", buildLogDialog));
        logLayout->addWidget(buildLog, 1);
        auto *buttonBox = new QDialogButtonBox(QDialogButtonBox::Close, buildLogDialog);
        buildCloseButton = buttonBox->button(QDialogButtonBox::Close);
        buildCloseButton->setEnabled(false);
        connect(buttonBox, &QDialogButtonBox::rejected, buildLogDialog, &QDialog::hide);
        logLayout->addWidget(buttonBox);
    }
    buildLog->clear();
    buildLog->appendPlainText("Requesting administrator authentication…");
    buildCloseButton->setEnabled(false);
    buildLogDialog->show();
    statusBar()->showMessage("ISO build is running", 0);

    QString quotedPath = path;
    quotedPath.replace("'", "'\\''");
    const QString command = QString("cd -- '%1' && exec ./steps.sh").arg(quotedPath);
    buildProcess->setProcessChannelMode(QProcess::MergedChannels);
    buildProcess->start(pkexecPath, {"/bin/bash", "-lc", command});
}

void MainWindow::appendBuildOutput()
{
    if (buildLog) {
        buildLog->moveCursor(QTextCursor::End);
        buildLog->insertPlainText(QString::fromLocal8Bit(buildProcess->readAllStandardOutput()));
        buildLog->moveCursor(QTextCursor::End);
    }
}

void MainWindow::finishBuild(int exitCode, QProcess::ExitStatus status)
{
    appendBuildOutput();
    const bool succeeded = status == QProcess::NormalExit && exitCode == 0;
    if (buildLog) {
        buildLog->appendPlainText(succeeded
            ? "\nBuild script finished successfully."
            : QString("\nBuild stopped with exit code %1: %2").arg(exitCode).arg(buildProcess->errorString()));
    }
    if (buildCloseButton)
        buildCloseButton->setEnabled(true);
    statusBar()->showMessage(succeeded ? "ISO build completed" : "ISO build failed or was cancelled", 8000);
}
