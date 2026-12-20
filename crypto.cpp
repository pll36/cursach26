#include "crypto.h"
#include "common.h"
#include <fstream>

using namespace std;

// FNV-1a, 32 бита: для каждого байта hash = (hash XOR байт) * FNV_PRIME.
// Начальное значение можно передать, чтобы продолжить хеш по частям.
uint32_t fnv1a(const void* data, size_t length, uint32_t hash) {
    const unsigned char* bytes = static_cast<const unsigned char*>(data);
    for (size_t i = 0; i < length; ++i) {
        hash ^= bytes[i];
        hash *= FNV_PRIME;
    }
    return hash;
}

// Хеш всего файла: он читается по одному байту, и в памяти файл целиком не хранится.
uint32_t hashFile(const string& path) {
    ifstream file(path, ios::binary);
    if (!file) throw FileError(openErrorText(path));
    uint32_t hash = FNV_OFFSET;
    char symbol;
    while (file.get(symbol)) {
        hash ^= static_cast<unsigned char>(symbol);
        hash *= FNV_PRIME;
    }
    if (file.bad()) throw FileError("ошибка чтения файла " + path);
    return hash;
}

// Быстрое возведение в степень по модулю (метод двоичных квадратов):
// base^exp mod mod. Если младший бит степени равен 1, результат умножается на base;
// затем base возводится в квадрат, а степень сдвигается вправо.
// Произведения не превышают (RSA_N-1)^2 < 2^32, поэтому uint32_t не переполняется.
uint32_t modPow(uint32_t base, uint32_t exp, uint32_t mod) {
    uint32_t result = 1;
    base %= mod;
    while (exp > 0) {
        if (exp & 1) result = (result * base) % mod;
        base = (base * base) % mod;
        exp >>= 1;
    }
    return result;
}

// Подпись: s = (h mod n)^d mod n.
uint32_t rsaSign(uint32_t hash) {
    return modPow(hash % RSA_N, RSA_D, RSA_N);
}

// Проверка: s^e mod n должно совпасть с h mod n.
bool rsaVerify(uint32_t hash, uint32_t signature) {
    if (signature >= RSA_N) return false;
    return modPow(signature, RSA_E, RSA_N) == hash % RSA_N;
}
