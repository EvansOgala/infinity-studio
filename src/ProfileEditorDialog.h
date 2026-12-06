#pragma once

#include <QDialog>
#include <QString>
#include <QStringList>
#include <QVector>

class QCheckBox;
class QPlainTextEdit;
class QTabWidget;

class ProfileEditorDialog : public QDialog
{
    Q_OBJECT

public:
    explicit ProfileEditorDialog(const QString &projectPath, QWidget *parent = nullptr);
    static QStringList validateProject(const QString &projectPath);
    static bool removeDuplicatePackageEntries(const QString &projectPath, int *removed,
        QString *backupPath, QString *error);

private:
    bool saveChanges();
    bool updateGuidedServices();
    QString scriptPath() const;
    static bool validateBash(const QString &script, QString *error);
    static bool validatePackages(const QString &text, QString *error);
    static bool validatePacmanConfig(const QString &text, QString *error);

    QString projectPath;
    QPlainTextEdit *packagesEdit;
    QPlainTextEdit *pacmanEdit;
    QString scriptText;
    QVector<QCheckBox *> serviceChecks;
    QTabWidget *tabs;
    int removedPackageDuplicates = 0;
    QStringList createdBackups;
};
