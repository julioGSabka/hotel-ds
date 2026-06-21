#ifndef HOTEL_CONFIG_LOADER_HPP
#define HOTEL_CONFIG_LOADER_HPP

#include <string>
#include <unordered_map>

/* =============================================================
 *  config_loader.hpp - leitor do arquivo de configuracao .cfg.
 *
 *  Formato deliberadamente simples "chave = valor" (sem JSON/YAML),
 *  para manter a camada de configuracao auditavel e sem dependencias
 *  externas (ver Secao 12 do CONTEXTO_PROJETO.md). Linhas em branco e
 *  iniciadas por '#' sao ignoradas.
 *
 *  Esta e a camada de orquestracao (C++), entao pode usar STL a
 *  vontade - so o nucleo de estruturas de dados e em C puro.
 * ============================================================= */

class ConfigLoader {
public:
    /* Carrega o arquivo. Retorna false se nao conseguir abrir. */
    bool load(const std::string& path);

    bool        has(const std::string& key) const;
    std::string getString(const std::string& key, const std::string& def = "") const;
    int         getInt(const std::string& key, int def = 0) const;
    double      getDouble(const std::string& key, double def = 0.0) const;
    bool        getBool(const std::string& key, bool def = false) const;

private:
    std::unordered_map<std::string, std::string> values_;
};

#endif /* HOTEL_CONFIG_LOADER_HPP */
