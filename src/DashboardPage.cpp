#include "DashboardPage.h"

#include <QHBoxLayout>
#include <QFileInfo>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

DashboardPage::DashboardPage(QWidget *parent)
    : QWidget(parent)
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(28, 24, 28, 24);
    layout->setSpacing(14);

    auto *title = new QLabel("Infinity Linux projects", this);
    title->setStyleSheet("font-size: 26px; font-weight: 700;");

    auto *subtitle = new QLabel(
        "Clone or open an ISO profile to manage its configuration and build workflow.", this);
    subtitle->setWordWrap(true);

    projectList = new QListWidget(this);
    projectList->setMinimumHeight(240);
    projectList->setAlternatingRowColors(true);

    newProjectBtn = new QPushButton("Clone a variant", this);
    openProjectBtn = new QPushButton("Open existing profile…", this);
    auto *buttonLayout = new QHBoxLayout;
    buttonLayout->addWidget(newProjectBtn);
    buttonLayout->addWidget(openProjectBtn);
    buttonLayout->addStretch();

    layout->addWidget(title);
    layout->addWidget(subtitle);
    layout->addWidget(projectList, 1);
    layout->addLayout(buttonLayout);

    connect(newProjectBtn, &QPushButton::clicked, this, &DashboardPage::newProjectRequested);
    connect(openProjectBtn, &QPushButton::clicked, this, &DashboardPage::openProjectRequested);
    connect(projectList, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem *item) {
        emit projectSelected(item->data(Qt::UserRole).toString());
    });
}

void DashboardPage::setRecentProjects(const QStringList &paths)
{
    projectList->clear();
    for (const QString &path : paths) {
        auto *item = new QListWidgetItem(QFileInfo(path).fileName(), projectList);
        item->setToolTip(path);
        item->setData(Qt::UserRole, path);
    }
    if (projectList->count() == 0) {
        auto *empty = new QListWidgetItem("No projects yet — clone Plasma or GNOME to get started.", projectList);
        empty->setFlags(Qt::NoItemFlags);
    }
}
