#pragma once

#include <QMainWindow>
#include <QProcess>

class DashboardPage;
class QDialog;
class QListWidget;
class QPlainTextEdit;
class QProgressDialog;
class QPushButton;
class QStackedWidget;
class ProjectPage;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private:
    void refreshRecentProjects();
    bool isIsoProfile(const QString &path) const;
    void openExistingProject();
    void startClone();
    void openProject(const QString &path);
    void rememberProject(const QString &path);
    void runBuild(const QString &path);
    void appendBuildOutput();
    void finishBuild(int exitCode, QProcess::ExitStatus status);

    QListWidget *sidebar;
    QStackedWidget *stack;
    DashboardPage *dashboard;
    ProjectPage *projectPage;
    QProcess *gitProcess;
    QProcess *buildProcess;
    QProgressDialog *cloneProgress;
    QDialog *buildLogDialog;
    QPlainTextEdit *buildLog;
    QPushButton *buildCloseButton;
    QString cloningPath;
    QString cloningName;
    QString cloningDesktop;
    QString cloningUrl;
    QString cloneOutput;
};
