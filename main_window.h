#pragma once
#include <QMainWindow>
#include <exception>
#include <string>
#include <vector>
#include "common.h"
#include "student.h"

class QComboBox;
class QLabel;
class QLineEdit;
class QMenu;
class QPushButton;
class QTabWidget;
class QTableWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    MainWindow();

private slots:
    void actCreateFile();
    void actCompact();
    void actAdd();
    void actEdit();
    void actDelete();
    void actCalc();
    void actFind();
    void actApplyView();
    void actResetView();
    void actForm();
    void actVerify();
    void actTamper();
    void actAbout();
    void actExit();
    void updateFilterControls();
    void onTabChanged();

private:
    void buildMenu();
    void buildUi();
    void addMenuAction(QMenu* menu, const QString& text, const char* slot);
    QPushButton* makeButton(const QString& text, const char* slot);
    void showFileError(const FileError& error);
    void showOtherError(const std::exception& error);

    void refreshStudents();
    void refreshStatement();
    void fillTable(QTableWidget* table, const std::vector<Student>& rows);
    QString selectedKey() const;

    bool searchActive;
    Student foundRecord;
    int appliedFilterMode;
    std::string appliedGroup;
    int32_t appliedMinGpa;
    int appliedType;
    int appliedSortField;
    bool appliedAscending;

    QTabWidget* tabs;
    QTableWidget* tableStud;
    QTableWidget* tableStmt;
    QLabel* infoStud;
    QLabel* infoStmt;
    QLabel* signLabel;
    QLineEdit* searchEdit;
    QLineEdit* filterValue;
    QComboBox* filterMode;
    QComboBox* filterType;
    QComboBox* sortField;
    QComboBox* sortDir;
};
