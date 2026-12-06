#pragma once

#include <QWidget>
#include <QStringList>

class QListWidget;
class QPushButton;

class DashboardPage : public QWidget
{
    Q_OBJECT

public:
    explicit DashboardPage(QWidget *parent = nullptr);

    void setRecentProjects(const QStringList &paths);

signals:
    void newProjectRequested();
    void openProjectRequested();
    void projectSelected(const QString &path);

private:
    QListWidget *projectList;

    QPushButton *newProjectBtn;
    QPushButton *openProjectBtn;
};
