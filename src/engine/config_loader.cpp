#include "config_loader.hpp"

#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

/* Remove espacos em branco do inicio e do fim de uma string. */
static std::string trim(const std::string& s) {
    size_t ini = 0;
    size_t fim = s.size();
    while (ini < fim && std::isspace((unsigned char)s[ini])) ini++;
    while (fim > ini && std::isspace((unsigned char)s[fim - 1])) fim--;
    return s.substr(ini, fim - ini);
}

bool ConfigLoader::load(const std::string& path) {
    std::ifstream in(path);
    if (!in.is_open()) {
        return false;
    }
    std::string linha;
    while (std::getline(in, linha)) {
        std::string l = trim(linha);
        if (l.empty() || l[0] == '#') {
            continue; /* comentario ou linha vazia */
        }
        size_t eq = l.find('=');
        if (eq == std::string::npos) {
            continue; /* linha mal formada: ignora em silencio */
        }
        std::string chave = trim(l.substr(0, eq));
        std::string valor = trim(l.substr(eq + 1));
        if (!chave.empty()) {
            values_[chave] = valor;
        }
    }
    return true;
}

bool ConfigLoader::has(const std::string& key) const {
    return values_.find(key) != values_.end();
}

std::string ConfigLoader::getString(const std::string& key,
                                    const std::string& def) const {
    auto it = values_.find(key);
    return (it != values_.end()) ? it->second : def;
}

int ConfigLoader::getInt(const std::string& key, int def) const {
    auto it = values_.find(key);
    if (it == values_.end()) return def;
    try {
        return std::stoi(it->second);
    } catch (...) {
        return def;
    }
}

double ConfigLoader::getDouble(const std::string& key, double def) const {
    auto it = values_.find(key);
    if (it == values_.end()) return def;
    try {
        return std::stod(it->second);
    } catch (...) {
        return def;
    }
}

bool ConfigLoader::getBool(const std::string& key, bool def) const {
    auto it = values_.find(key);
    if (it == values_.end()) return def;
    std::string v = it->second;
    std::transform(v.begin(), v.end(), v.begin(),
                   [](unsigned char c) { return (char)std::tolower(c); });
    if (v == "true" || v == "1" || v == "sim" || v == "yes") return true;
    if (v == "false" || v == "0" || v == "nao" || v == "no") return false;
    return def;
}
