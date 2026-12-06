#pragma once

#include <QDialog>

class QComboBox;
class QLineEdit;

class NewProjectDialog : public QDialog
{
    Q_OBJECT

public:
    explicit NewProjectDialog(QWidget *parent = nullptr);

    QString projectName() const;
    QString desktopEnvironment() const;
    QString destinationPath() const;
    QString remoteUrl() const;

private slots:
    void browseForParentDirectory();
    void updateSuggestedName();
    void accept() override;

private:
    QComboBox *desktopBox;
    QLineEdit *nameEdit;
    QLineEdit *parentDirectoryEdit;
};
