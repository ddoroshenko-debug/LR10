#include <iostream>
#include <iomanip>
#include <string>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

using namespace std;

const string DEFAULT_NETWORK = "192.168.1.0/24";
const string DEFAULT_MASK    = "26";


static bool parseIp(const string &s, uint32_t &out) {
    unsigned a, b, c, d;
    char tail;
    if (sscanf(s.c_str(), "%u.%u.%u.%u%c", &a, &b, &c, &d, &tail) != 4) return false;
    if (a > 255 || b > 255 || c > 255 || d > 255) return false;
    out = (a << 24) | (b << 16) | (c << 8) | d;
    return true;
}

static string ipToStr(uint32_t ip) {
    return to_string((ip >> 24) & 255) + "." + to_string((ip >> 16) & 255) + "." +
           to_string((ip >> 8) & 255) + "." + to_string(ip & 255);
}


static bool parsePrefix(const string &s, int &prefix) {
    string t = s;
    if (!t.empty() && t[0] == '/') t = t.substr(1);

    if (t.find('.') != string::npos) {
        uint32_t m;
        if (!parseIp(t, m)) return false;
        uint32_t inv = ~m;
        if ((inv & (inv + 1)) != 0) return false;   
        prefix = 0;
        while (m & 0x80000000u) { prefix++; m <<= 1; }
        return true;
    }

    if (t.empty() || t.size() > 2) return false;
    for (char ch : t) if (ch < '0' || ch > '9') return false;
    prefix = stoi(t);
    return prefix <= 32;
}

static bool parseCidr(const string &s, uint32_t &ip, int &prefix) {
    size_t slash = s.find('/');
    if (slash == string::npos) return false;
    if (!parseIp(s.substr(0, slash), ip)) return false;
    string p = s.substr(slash + 1);
    if (p.find('.') != string::npos) return false;
    return parsePrefix(p, prefix);
}

static uint32_t maskFromPrefix(int p) {
    return p == 0 ? 0 : (0xFFFFFFFFu << (32 - p));
}

static void printHelp(const char *prog) {
    cout << "Використання:\n"
         << "  " << prog << " <мережа/префікс> <маска підмереж>\n"
         << "  " << prog << " --network=<мережа/префікс> --subnetMask=<маска>\n\n"
         << "Прапорці:\n"
         << "  --network=<CIDR>     Адреса мережі з маскою (за замовчуванням: " << DEFAULT_NETWORK << ")\n"
         << "  --subnetMask=<маска> Маска підмереж: 26, /26 або 255.255.255.192 (за замовчуванням: " << DEFAULT_MASK << ")\n"
         << "  --help               Показати цю довідку\n\n"
         << "Приклади:\n"
         << "  " << prog << " 10.10.1.0/26 27\n"
         << "  " << prog << " 192.168.1.0/28 255.255.255.252\n"
         << "  " << prog << " --network=10.0.0.0/22 --subnetMask=26\n";
}

int main(int argc, char *argv[]) {
    string network = DEFAULT_NETWORK;
    string mask    = DEFAULT_MASK;
    int positional = 0;

    for (int i = 1; i < argc; i++) {
        string arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            printHelp(argv[0]);
            return 0;
        } else if (arg.rfind("--network=", 0) == 0) {
            network = arg.substr(10);
        } else if (arg.rfind("--subnetMask=", 0) == 0) {
            mask = arg.substr(13);
        } else if (arg == "--network" && i + 1 < argc) {
            network = argv[++i];
        } else if (arg == "--subnetMask" && i + 1 < argc) {
            mask = argv[++i];
        } else if (arg.rfind("--", 0) != 0 && positional < 2) {
            if (positional == 0) network = arg; else mask = arg;
            positional++;
        } else {
            cerr << "Невідомий аргумент: " << arg << "\n\n";
            printHelp(argv[0]);
            return 1;
        }
    }

    uint32_t ip;
    int oldPrefix, newPrefix;

    if (!parseCidr(network, ip, oldPrefix)) {
        cerr << "Помилка: некоректна адреса мережі '" << network << "' (очікується формат a.b.c.d/N)\n";
        return 1;
    }
    if (!parsePrefix(mask, newPrefix)) {
        cerr << "Помилка: некоректна маска підмереж '" << mask << "'\n";
        return 1;
    }
    if (newPrefix < oldPrefix) {
        cerr << "Помилка: маска підмереж /" << newPrefix
             << " не може бути меншою за маску мережі /" << oldPrefix << "\n";
        return 1;
    }

    uint32_t netAddr = ip & maskFromPrefix(oldPrefix);   
    uint64_t subnets = 1ULL << (newPrefix - oldPrefix);
    uint64_t size    = 1ULL << (32 - newPrefix);
    uint64_t hosts   = (newPrefix >= 31) ? size : size - 2;  

    const string line(70, '-');

    cout << "Вхідна мережа: " << ipToStr(netAddr) << "/" << oldPrefix << "\n";
    cout << "Нова маска підмережі: /" << newPrefix << "\n";
    cout << line << "\n";
    cout << "Кількість підмереж: " << subnets << "\n";
    cout << "Кількість хостів в одній підмережі: " << hosts << "\n";
    cout << line << "\n";
    cout << left << setw(20) << "Підмережа" << setw(18) << "Перший Хост"
         << setw(18) << "Останній Хост" << "Broadcast\n";
    cout << line << "\n";

    for (uint64_t i = 0; i < subnets; i++) {
        uint32_t start = netAddr + (uint32_t)(i * size);
        uint32_t last  = start + (uint32_t)(size - 1);          
        uint32_t first = (newPrefix >= 31) ? start : start + 1;
        uint32_t lastH = (newPrefix >= 31) ? last  : last - 1;

        cout << left << setw(20) << (ipToStr(start) + "/" + to_string(newPrefix))
             << setw(18) << ipToStr(first)
             << setw(18) << ipToStr(lastH)
             << ipToStr(last) << "\n";
    }
    return 0;
}