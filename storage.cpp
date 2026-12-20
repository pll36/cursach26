#include "storage.h"
#include "common.h"
#include <cstdio>
#include <fstream>
#include <sys/stat.h>

using namespace std;

// Проверяет только наличие файла, а не возможность его прочитать.
// Если файл есть, но доступ к нему запрещён, функция возвращает true, и ошибка
// доступа сообщается при открытии. Иначе «Создать пустой файл» молча стёр бы
// недоступный для чтения файл (ТЗ 4.3.2).
bool fileExists(const string& path) {
    struct stat info;
    return stat(path.c_str(), &info) == 0;
}

void createEmpty(const string& path) {
    ofstream file(path, ios::binary | ios::trunc);
    if (!file) throw FileError("не удалось создать файл " + path);
}

// Число записей = размер файла / размер записи. Если размер не кратен 136,
// файл повреждён или оборван, и работа с ним прекращается.
size_t countRecords(const string& path) {
    ifstream file(path, ios::binary | ios::ate);
    if (!file) throw FileError(openErrorText(path));
    streamoff size = file.tellg();
    if (size < 0 || size % sizeof(Student) != 0)
        throw FileError("файл " + path + " повреждён (неверный размер)");
    return size / sizeof(Student);
}

// Чтение записи по номеру без загрузки файла в память: позиция в файле = index * sizeof(Student).
// Каждая прочитанная запись проверяется (isRecordValid), чтобы повреждение было замечено сразу.
void readAt(const string& path, size_t index, Student& student) {
    ifstream file(path, ios::binary);
    if (!file) throw FileError(openErrorText(path));
    file.seekg(index * sizeof(Student));
    file.read(reinterpret_cast<char*>(&student), sizeof(Student));
    if (!file) throw FileError("ошибка чтения файла " + path);
    if (!isRecordValid(student))
        throw FileError("запись №" + to_string(index + 1) + " в файле " + path +
                        " повреждена (недопустимые данные)");
}

// Запись на прежнее место: открытие in|out не обрезает файл, остальные записи не затрагиваются.
void writeAt(const string& path, size_t index, const Student& student) {
    fstream file(path, ios::binary | ios::in | ios::out);
    if (!file) throw FileError(openErrorText(path));
    file.seekp(index * sizeof(Student));
    file.write(reinterpret_cast<const char*>(&student), sizeof(Student));
    file.flush();
    if (!file) throw FileError("ошибка записи в файл " + path);
}

// Новая запись дописывается в конец файла (режим app).
void appendRecord(const string& path, const Student& student) {
    ofstream file(path, ios::binary | ios::app);
    if (!file) throw FileError(openErrorText(path));
    file.write(reinterpret_cast<const char*>(&student), sizeof(Student));
    file.flush();
    if (!file) throw FileError("ошибка записи в файл " + path);
}

// Основной файл заменяется только после полностью подготовленного временного (ТЗ 4.4.9).
// Порядок: 1) target -> target.bak; 2) tmp -> target; 3) удаление .bak.
// Если шаг 2 не удался, .bak возвращается на место, и данные не теряются.
void replaceFile(const string& tmpPath, const string& target) {
    string backup = target + ".bak";
    remove(backup.c_str());
    bool targetExists = fileExists(target);
    if (targetExists && rename(target.c_str(), backup.c_str()) != 0)
        throw FileError("не удалось подготовить замену файла " + target);
    if (rename(tmpPath.c_str(), target.c_str()) != 0) {
        if (targetExists) rename(backup.c_str(), target.c_str());
        throw FileError("не удалось заменить файл " + target + " (исходный сохранён)");
    }
    if (targetExists) remove(backup.c_str());
}
