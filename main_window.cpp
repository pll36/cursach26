#include "main_window.h"
#include "common.h"
#include "crypto.h"
#include "gui_util.h"
#include "ops.h"
#include "sortfilter.h"
#include "statement.h"
#include "storage.h"
#include "student_dialog.h"
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QPushButton>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

using namespace std;

static const char* const STYLE_ERROR = "color: #c62828;";
static const char* const STYLE_INFO  = "";

MainWindow::MainWindow()
    : searchActive(false), appliedFilterMode(0), appliedMinGpa(0), appliedType(0),
      appliedSortField(0), appliedAscending(true) {
    clearStudent(foundRecord);
    setWindowTitle(U8("ИСНС-ЭП — Начисление стипендий с имитацией ЭП ведомостей"));
    resize(1000, 640);
    buildMenu();
    buildUi();
    refreshStudents();
    refreshStatement();
    statusBar()->showMessage(U8("Готово к работе."));
}

void MainWindow::addMenuAction(QMenu* menu, const QString& text, const char* slot) {
    QAction* action = menu->addAction(text);
    connect(action, SIGNAL(triggered()), this, slot);
}

QPushButton* MainWindow::makeButton(const QString& text, const char* slot) {
    QPushButton* button = new QPushButton(text);
    connect(button, SIGNAL(clicked()), this, slot);
    return button;
}

// Ошибки файлов обрабатываются в каждом действии: программа не закрывается (ТЗ 4.4.3)
void MainWindow::showFileError(const FileError& error) {
    showError(this, U8("Ошибка файла: ") + fromStd(error.what()) + U8(".\nОперация не выполнена."));
    refreshStudents();
    refreshStatement();
}

void MainWindow::showOtherError(const exception& error) {
    showError(this, U8("Ошибка: ") + fromStd(error.what()) + U8(".\nОперация не выполнена."));
}

void MainWindow::buildMenu() {
    QMenu* fileMenu = menuBar()->addMenu(U8("&Файл"));
    addMenuAction(fileMenu, U8("Создать пустой файл данных"), SLOT(actCreateFile()));
    addMenuAction(fileMenu, U8("Упаковать файл (убрать удалённые записи)"), SLOT(actCompact()));
    fileMenu->addSeparator();
    addMenuAction(fileMenu, U8("Выход"), SLOT(actExit()));

    QMenu* recordMenu = menuBar()->addMenu(U8("&Записи"));
    addMenuAction(recordMenu, U8("Добавить запись…"), SLOT(actAdd()));
    addMenuAction(recordMenu, U8("Изменить выбранную…"), SLOT(actEdit()));
    addMenuAction(recordMenu, U8("Удалить выбранную"), SLOT(actDelete()));
    recordMenu->addSeparator();
    addMenuAction(recordMenu, U8("Пересчитать стипендии"), SLOT(actCalc()));

    QMenu* statementMenu = menuBar()->addMenu(U8("&Ведомость"));
    addMenuAction(statementMenu, U8("Сформировать и подписать…"), SLOT(actForm()));
    addMenuAction(statementMenu, U8("Проверить подпись"), SLOT(actVerify()));
    addMenuAction(statementMenu, U8("Испортить ведомость (демонстрация)"), SLOT(actTamper()));

    QMenu* helpMenu = menuBar()->addMenu(U8("&Справка"));
    addMenuAction(helpMenu, U8("О программе"), SLOT(actAbout()));
}

static QTableWidget* makeTable() {
    QTableWidget* table = new QTableWidget;
    table->setColumnCount(6);
    QStringList headers;
    headers << U8("Зачётка") << U8("ФИО") << U8("Группа") << U8("Ср. балл")
            << U8("Стипендия") << U8("Сумма, руб.");
    table->setHorizontalHeaderLabels(headers);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setAlternatingRowColors(true);
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    return table;
}

void MainWindow::buildUi() {
    tabs = new QTabWidget;

    QWidget* pageStud = new QWidget;
    QVBoxLayout* layoutStud = new QVBoxLayout(pageStud);

    QHBoxLayout* rowButtons = new QHBoxLayout;
    rowButtons->addWidget(makeButton(U8("Добавить…"), SLOT(actAdd())));
    rowButtons->addWidget(makeButton(U8("Изменить…"), SLOT(actEdit())));
    rowButtons->addWidget(makeButton(U8("Удалить"), SLOT(actDelete())));
    rowButtons->addWidget(makeButton(U8("Пересчитать стипендии"), SLOT(actCalc())));
    rowButtons->addStretch();

    QHBoxLayout* rowSearch = new QHBoxLayout;
    searchEdit = new QLineEdit;
    searchEdit->setPlaceholderText(U8("номер зачётки, например 1001"));
    searchEdit->setMaximumWidth(260);
    rowSearch->addWidget(new QLabel(U8("Поиск по номеру зачётки:")));
    rowSearch->addWidget(searchEdit);
    rowSearch->addWidget(makeButton(U8("Найти"), SLOT(actFind())));
    rowSearch->addStretch();
    connect(searchEdit, SIGNAL(returnPressed()), this, SLOT(actFind()));

    QHBoxLayout* rowView = new QHBoxLayout;
    filterMode = new QComboBox;
    filterMode->addItem(U8("Без фильтра"));
    filterMode->addItem(U8("Группа"));
    filterMode->addItem(U8("Балл не ниже"));
    filterMode->addItem(U8("Вид стипендии"));
    filterValue = new QLineEdit;
    filterValue->setMaximumWidth(160);
    filterType = new QComboBox;
    filterType->addItem(U8("нет"));
    filterType->addItem(U8("социальная"));
    filterType->addItem(U8("академическая"));
    filterType->addItem(U8("повышенная"));
    sortField = new QComboBox;
    sortField->addItem(U8("порядок файла"));
    sortField->addItem(U8("ФИО"));
    sortField->addItem(U8("Группа"));
    sortField->addItem(U8("Средний балл"));
    sortField->addItem(U8("Сумма"));
    sortDir = new QComboBox;
    sortDir->addItem(U8("по возрастанию"));
    sortDir->addItem(U8("по убыванию"));
    rowView->addWidget(new QLabel(U8("Фильтр:")));
    rowView->addWidget(filterMode);
    rowView->addWidget(filterValue);
    rowView->addWidget(filterType);
    rowView->addSpacing(16);
    rowView->addWidget(new QLabel(U8("Сортировка:")));
    rowView->addWidget(sortField);
    rowView->addWidget(sortDir);
    rowView->addWidget(makeButton(U8("Применить"), SLOT(actApplyView())));
    rowView->addWidget(makeButton(U8("Показать всё"), SLOT(actResetView())));
    rowView->addStretch();
    connect(filterMode, SIGNAL(currentIndexChanged(int)), this, SLOT(updateFilterControls()));

    infoStud = new QLabel;
    infoStud->setWordWrap(true);
    tableStud = makeTable();

    layoutStud->addLayout(rowButtons);
    layoutStud->addLayout(rowSearch);
    layoutStud->addLayout(rowView);
    layoutStud->addWidget(infoStud);
    layoutStud->addWidget(tableStud, 1);
    tabs->addTab(pageStud, U8("Студенты (исходный файл)"));

    QWidget* pageStmt = new QWidget;
    QVBoxLayout* layoutStmt = new QVBoxLayout(pageStmt);
    QHBoxLayout* rowStmt = new QHBoxLayout;
    rowStmt->addWidget(makeButton(U8("Сформировать и подписать…"), SLOT(actForm())));
    rowStmt->addWidget(makeButton(U8("Проверить подпись"), SLOT(actVerify())));
    rowStmt->addWidget(makeButton(U8("Испортить ведомость (демо)"), SLOT(actTamper())));
    rowStmt->addStretch();
    infoStmt = new QLabel;
    infoStmt->setWordWrap(true);
    tableStmt = makeTable();
    signLabel = new QLabel;
    signLabel->setWordWrap(true);
    signLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    layoutStmt->addLayout(rowStmt);
    layoutStmt->addWidget(infoStmt);
    layoutStmt->addWidget(tableStmt, 1);
    layoutStmt->addWidget(signLabel);
    tabs->addTab(pageStmt, U8("Ведомость (второй файл)"));

    connect(tabs, SIGNAL(currentChanged(int)), this, SLOT(onTabChanged()));

    setCentralWidget(tabs);
    updateFilterControls();
}

void MainWindow::updateFilterControls() {
    int mode = filterMode->currentIndex();
    filterValue->setVisible(mode == 1 || mode == 2);
    filterType->setVisible(mode == 3);
    filterValue->setPlaceholderText(mode == 1 ? U8("например АБ-11") : U8("от 2.00 до 5.00"));
}

void MainWindow::onTabChanged() {
    refreshStudents();
    refreshStatement();
}

void MainWindow::fillTable(QTableWidget* table, const vector<Student>& rows) {
    table->setRowCount(rows.size());
    for (size_t i = 0; i < rows.size(); ++i) {
        const Student& student = rows[i];
        QTableWidgetItem* gpaItem = new QTableWidgetItem(
            QString("%1.%2").arg(student.gpa100 / 100).arg(student.gpa100 % 100, 2, 10, QChar('0')));
        QTableWidgetItem* amountItem = new QTableWidgetItem(QString::number(student.amount));
        gpaItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        amountItem->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
        table->setItem(i, 0, new QTableWidgetItem(QString::fromUtf8(student.zachetka)));
        table->setItem(i, 1, new QTableWidgetItem(QString::fromUtf8(student.fio)));
        table->setItem(i, 2, new QTableWidgetItem(QString::fromUtf8(student.group)));
        table->setItem(i, 3, gpaItem);
        table->setItem(i, 4, new QTableWidgetItem(QString::fromUtf8(stipName(student.stipType))));
        table->setItem(i, 5, amountItem);
    }
}

QString MainWindow::selectedKey() const {
    int row = tableStud->currentRow();
    if (row < 0 || tableStud->selectedItems().isEmpty() || !tableStud->item(row, 0)) return QString();
    return tableStud->item(row, 0)->text();
}

void MainWindow::refreshStudents() {
    tableStud->setRowCount(0);
    if (!fileExists(FILE_STUDENTS)) {
        infoStud->setStyleSheet(STYLE_INFO);
        infoStud->setText(U8("Файл данных ещё не создан. Создайте его (Файл → Создать пустой файл) "
                             "или сразу добавьте первую запись."));
        return;
    }
    try {
        if (searchActive) {
            vector<Student> one(1, foundRecord);
            fillTable(tableStud, one);
            infoStud->setStyleSheet(STYLE_INFO);
            infoStud->setText(U8("Результат поиска. Нажмите «Показать всё», чтобы вернуться к полному списку."));
            return;
        }
        vector<Student> all = loadActive(FILE_STUDENTS);
        vector<Student> shown = all;
        if (appliedFilterMode == 1) shown = filterByGroup(shown, appliedGroup);
        else if (appliedFilterMode == 2) shown = filterByMinGpa(shown, appliedMinGpa);
        else if (appliedFilterMode == 3) shown = filterByType(shown, appliedType);
        if (appliedSortField > 0) sortStudents(shown, appliedSortField, appliedAscending);
        fillTable(tableStud, shown);

        infoStud->setStyleSheet(STYLE_INFO);
        if (all.empty())
            infoStud->setText(U8("Файл пуст: записей нет."));
        else if (shown.empty())
            infoStud->setText(U8("Нет записей, удовлетворяющих условию фильтра (всего в файле: %1).").arg(all.size()));
        else
            infoStud->setText(U8("Показано записей: %1 из %2.").arg(shown.size()).arg(all.size()));
    } catch (const FileError& error) {
        infoStud->setStyleSheet(STYLE_ERROR);
        infoStud->setText(U8("Ошибка чтения: ") + fromStd(error.what()) + U8(". Операция прекращена."));
    }
}

void MainWindow::refreshStatement() {
    tableStmt->setRowCount(0);
    signLabel->setText(QString());
    if (!fileExists(FILE_STATEMENT)) {
        infoStmt->setStyleSheet(STYLE_INFO);
        infoStmt->setText(U8("Ведомость ещё не сформирована. Нажмите «Сформировать и подписать»."));
        return;
    }
    try {
        SignInfo signInfo;
        verifyStatement(FILE_STATEMENT, FILE_SIGNATURE, signInfo);
        QString numbers = U8("h = %1,  h mod n = %2 (n = %3),  s = %4")
                              .arg(signInfo.hash).arg(signInfo.hashMod).arg(RSA_N).arg(signInfo.sig);
        if (signInfo.valid) {
            signLabel->setStyleSheet("color: #1a7f37; font-weight: bold;");
            signLabel->setText(U8("ПОДПИСЬ ВЕРНА: ведомость не изменялась после подписания.\n") + numbers);
        } else {
            signLabel->setStyleSheet("color: #c62828; font-weight: bold;");
            signLabel->setText(U8("ПОДПИСЬ НЕДЕЙСТВИТЕЛЬНА: ведомость была изменена!\n") + numbers);
        }
    } catch (const FileError& error) {
        signLabel->setStyleSheet(STYLE_ERROR);
        signLabel->setText(U8("Подпись не проверена: ") + fromStd(error.what()));
    }
    try {
        vector<Student> rows = loadActive(FILE_STATEMENT);
        fillTable(tableStmt, rows);
        infoStmt->setStyleSheet(STYLE_INFO);
        if (rows.empty()) infoStmt->setText(U8("Ведомость пуста."));
        else infoStmt->setText(U8("Записей в ведомости: %1.").arg(rows.size()));
    } catch (const FileError& error) {
        infoStmt->setStyleSheet(STYLE_ERROR);
        infoStmt->setText(U8("Ошибка чтения ведомости: ") + fromStd(error.what()));
    }
}

void MainWindow::actCreateFile() {
    try {
        if (fileExists(FILE_STUDENTS) &&
            !askYesNo(this, U8("Подтверждение"),
                      U8("Файл данных уже существует. Все записи будут удалены. Продолжить?"))) {
            statusBar()->showMessage(U8("Операция отменена. Данные не изменены."), 5000);
            return;
        }
        createEmpty(FILE_STUDENTS);
        searchActive = false;
        refreshStudents();
        statusBar()->showMessage(U8("Пустой файл данных создан."), 5000);
    } catch (const FileError& error) {
        showFileError(error);
    } catch (const exception& error) {
        showOtherError(error);
    }
}

void MainWindow::actCompact() {
    try {
        if (!askYesNo(this, U8("Подтверждение"),
                      U8("Физически удалить из файла записи, помеченные как удалённые?")))
            return;
        size_t removed = compactFile(FILE_STUDENTS);
        searchActive = false;
        refreshStudents();
        statusBar()->showMessage(U8("Файл упакован. Удалено записей: %1.").arg(removed), 6000);
    } catch (const FileError& error) {
        showFileError(error);
    } catch (const exception& error) {
        showOtherError(error);
    }
}

void MainWindow::actAdd() {
    try {
        StudentDialog dialog(this, nullptr);
        if (dialog.exec() != QDialog::Accepted) {
            statusBar()->showMessage(U8("Добавление отменено. Данные не изменены."), 5000);
            return;
        }
        bool fileExistedBefore = fileExists(FILE_STUDENTS);
        if (!addRecord(FILE_STUDENTS, dialog.result())) {
            showError(this, U8("Запись не добавлена: номер зачётки уже существует."));
            return;
        }
        searchActive = false;
        refreshStudents();
        if (!fileExistedBefore)
            statusBar()->showMessage(U8("Файл %1 создан, запись сохранена.").arg(U8(FILE_STUDENTS)), 6000);
        else
            statusBar()->showMessage(U8("Запись добавлена."), 5000);
    } catch (const FileError& error) {
        showFileError(error);
    } catch (const exception& error) {
        showOtherError(error);
    }
}

void MainWindow::actEdit() {
    try {
        QString key = selectedKey();
        if (key.isEmpty()) {
            showInfo(this, U8("Выберите запись в таблице «Студенты»."));
            return;
        }
        int index = findByKey(FILE_STUDENTS, toStd(key));
        if (index < 0) {
            showError(this, U8("Запись не найдена в файле."));
            refreshStudents();
            return;
        }
        Student student;
        readAt(FILE_STUDENTS, index, student);

        StudentDialog dialog(this, &student);
        if (dialog.exec() != QDialog::Accepted) {
            statusBar()->showMessage(U8("Изменение отменено. Данные не изменены."), 5000);
            return;
        }
        if (!askYesNo(this, U8("Подтверждение"), U8("Сохранить изменения записи %1?").arg(key))) {
            statusBar()->showMessage(U8("Изменение отменено. Данные не изменены."), 5000);
            return;
        }
        writeAt(FILE_STUDENTS, index, dialog.result());
        searchActive = false;
        refreshStudents();
        statusBar()->showMessage(U8("Запись изменена."), 5000);
    } catch (const FileError& error) {
        showFileError(error);
    } catch (const exception& error) {
        showOtherError(error);
    }
}

void MainWindow::actDelete() {
    try {
        QString key = selectedKey();
        if (key.isEmpty()) {
            showInfo(this, U8("Выберите запись в таблице «Студенты»."));
            return;
        }
        int index = findByKey(FILE_STUDENTS, toStd(key));
        if (index < 0) {
            showError(this, U8("Запись не найдена в файле."));
            refreshStudents();
            return;
        }
        Student student;
        readAt(FILE_STUDENTS, index, student);
        QString question = U8("Удалить запись?\n\n%1 — %2, группа %3")
                               .arg(key).arg(QString::fromUtf8(student.fio)).arg(QString::fromUtf8(student.group));
        if (!askYesNo(this, U8("Подтверждение удаления"), question)) {
            statusBar()->showMessage(U8("Удаление отменено. Данные не изменены."), 5000);
            return;
        }
        markDeleted(FILE_STUDENTS, toStd(key));
        searchActive = false;
        refreshStudents();
        statusBar()->showMessage(U8("Запись удалена."), 5000);
    } catch (const FileError& error) {
        showFileError(error);
    } catch (const exception& error) {
        showOtherError(error);
    }
}

void MainWindow::actCalc() {
    try {
        if (!askYesNo(this, U8("Подтверждение"), U8("Пересчитать стипендии для всех записей по среднему баллу?")))
            return;
        calcAll(FILE_STUDENTS);
        searchActive = false;
        refreshStudents();
        statusBar()->showMessage(U8("Стипендии пересчитаны."), 5000);
    } catch (const FileError& error) {
        showFileError(error);
    } catch (const exception& error) {
        showOtherError(error);
    }
}

void MainWindow::actFind() {
    try {
        string key = toStd(searchEdit->text().trimmed());
        string errorText;
        if (!validateKey(key, errorText)) {
            showWarning(this, fromStd(errorText) + U8("."));
            return;
        }
        // Поиск без вспомогательного массива (ТЗ 4.2.5)
        int index = findByKey(FILE_STUDENTS, key);
        if (index < 0) {
            showInfo(this, U8("Совпадений не найдено."));
            return;
        }
        readAt(FILE_STUDENTS, index, foundRecord);
        searchActive = true;
        refreshStudents();
        tableStud->selectRow(0);
    } catch (const FileError& error) {
        showFileError(error);
    } catch (const exception& error) {
        showOtherError(error);
    }
}

void MainWindow::actApplyView() {
    int mode = filterMode->currentIndex();
    string group;
    int32_t gpa = 0;
    if (mode == 1) {
        group = toStd(filterValue->text().trimmed());
        if (group.empty()) {
            showWarning(this, U8("Введите группу для фильтрации."));
            return;
        }
    } else if (mode == 2) {
        if (!parseGpa(toStd(filterValue->text().trimmed()), gpa)) {
            showWarning(this, U8("Минимальный балл: введите число от 2.00 до 5.00."));
            return;
        }
    }
    appliedFilterMode = mode;
    appliedGroup = group;
    appliedMinGpa = gpa;
    appliedType = filterType->currentIndex();
    appliedSortField = sortField->currentIndex();
    appliedAscending = sortDir->currentIndex() == 0;
    searchActive = false;
    refreshStudents();
}

void MainWindow::actResetView() {
    appliedFilterMode = 0;
    appliedSortField = 0;
    appliedAscending = true;
    searchActive = false;
    filterMode->setCurrentIndex(0);
    filterValue->clear();
    sortField->setCurrentIndex(0);
    sortDir->setCurrentIndex(0);
    searchEdit->clear();
    refreshStudents();
}

void MainWindow::actForm() {
    try {
        QInputDialog dialog(this);
        dialog.setWindowTitle(U8("Формирование ведомости"));
        dialog.setLabelText(U8("Группа для ведомости (оставьте пустым — все группы):"));
        dialog.setInputMode(QInputDialog::TextInput);
        dialog.setOkButtonText(U8("Сформировать"));
        dialog.setCancelButtonText(U8("Отмена"));
        if (dialog.exec() != QDialog::Accepted) {
            statusBar()->showMessage(U8("Формирование ведомости отменено."), 5000);
            return;
        }
        size_t count = formStatement(FILE_STUDENTS, FILE_STATEMENT, toStd(dialog.textValue().trimmed()));
        SignInfo signInfo;
        signStatement(FILE_STATEMENT, FILE_SIGNATURE, signInfo);
        tabs->setCurrentIndex(1);
        refreshStatement();
        if (count == 0)
            statusBar()->showMessage(U8("Подходящих записей нет: ведомость пуста."), 6000);
        else
            statusBar()->showMessage(U8("Ведомость сформирована и подписана. Записей: %1.").arg(count), 6000);
    } catch (const FileError& error) {
        showFileError(error);
    } catch (const exception& error) {
        showOtherError(error);
    }
}

void MainWindow::actVerify() {
    tabs->setCurrentIndex(1);
    if (!fileExists(FILE_STATEMENT)) {
        showInfo(this, U8("Ведомость ещё не сформирована."));
        return;
    }
    refreshStatement();
    statusBar()->showMessage(U8("Подпись проверена."), 4000);
}

void MainWindow::actTamper() {
    try {
        if (!fileExists(FILE_STATEMENT)) {
            showInfo(this, U8("Ведомость ещё не сформирована."));
            return;
        }
        if (!askYesNo(this, U8("Демонстрация подделки"),
                      U8("Изменить один байт ведомости, чтобы проверить обнаружение подделки?")))
            return;
        tamperStatement(FILE_STATEMENT);
        tabs->setCurrentIndex(1);
        refreshStatement();
        statusBar()->showMessage(U8("Ведомость изменена. Обратите внимание на статус подписи."), 7000);
    } catch (const FileError& error) {
        showFileError(error);
    } catch (const exception& error) {
        showOtherError(error);
    }
}

void MainWindow::actAbout() {
    showInfo(this, U8("ИС начисления стипендий (ИСНС-ЭП)\n"
                      "с имитацией электронной подписи ведомостей.\n\n"
                      "Курсовая работа по дисциплине «Программирование».\n"
                      "Хранение данных: бинарные файлы. Подпись: учебный RSA над FNV-1a."));
}

void MainWindow::actExit() { close(); }
