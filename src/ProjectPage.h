#pragma once

#include "Project.h"

#include <QWidget>

class QVBoxLayout;

class ProjectPage : public QWidget
{
    Q_OBJECT

public:
    explicit ProjectPage(QWidget *parent = nullptr);
    void setProject(const Project &project);

signals:
    void buildRequested(const QString &path);

private:
    void rebuildFileList();

    Project project;
    QVBoxLayout *fileLayout;
};
