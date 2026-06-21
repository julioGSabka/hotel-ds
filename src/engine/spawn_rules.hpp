#ifndef HOTEL_SPAWN_RULES_HPP
#define HOTEL_SPAWN_RULES_HPP

#include <string>
#include "config_loader.hpp"

extern "C" {
#include "../core/common.h"
}

/* =============================================================
 *  spawn_rules.hpp - regras de geracao de tarefas-filhas (header-only).
 *
 *  Modela a "cadeia de geracao": ao concluir uma tarefa de um
 *  departamento, com certa probabilidade nasce uma tarefa-filha em
 *  outro departamento (ex.: Servico de Quarto -> Lavanderia). As
 *  regras vem do .cfg no formato:
 *      spawn.<origem> = <destino>:<probabilidade>
 *  com "nenhum" significando que aquele departamento nao gera filha.
 *
 *  Ter isso configuravel (e nao fixo no codigo) foi uma decisao de
 *  projeto: permite mudar o comportamento da simulacao sem recompilar
 *  e facilita justificar as proporcoes no relatorio.
 * ============================================================= */

class SpawnRules {
public:
    /* Le todas as chaves spawn.<dept> do config. Departamentos sem
     * regra explicita ficam como "nenhum" (nao geram filha). */
    void loadFromConfig(const ConfigLoader& cfg) {
        for (int d = 0; d < DEPT_COUNT; d++) {
            rules_[d].none = true;
            rules_[d].target = DEPT_LIMPEZA;
            rules_[d].probability = 0.0;

            std::string chave = std::string("spawn.") + department_name((Department)d);
            std::string valor = cfg.getString(chave, "");
            if (valor.empty()) {
                continue;
            }
            /* formato esperado "destino:prob" */
            size_t sep = valor.find(':');
            if (sep == std::string::npos) {
                continue;
            }
            std::string alvo = valor.substr(0, sep);
            std::string prob = valor.substr(sep + 1);

            if (alvo == "nenhum") {
                rules_[d].none = true;
                continue;
            }
            Department td = department_from_name(alvo.c_str());
            if (td == DEPT_COUNT) {
                continue; /* destino invalido: trata como "nenhum" */
            }
            rules_[d].none = false;
            rules_[d].target = td;
            try {
                rules_[d].probability = std::stod(prob);
            } catch (...) {
                rules_[d].probability = 0.0;
            }
        }
    }

    /* Decide se uma tarefa do departamento 'source' gera filha.
     * 'draw' deve ser um numero uniforme em [0,1) sorteado pelo chamador
     * (mantemos a fonte de aleatoriedade fora desta classe para a
     * simulacao ser reproduzivel a partir de uma unica semente).
     * Em caso afirmativo, preenche 'out' com o departamento destino. */
    bool maybeSpawn(Department source, double draw, Department& out) const {
        if (source < 0 || source >= DEPT_COUNT) {
            return false;
        }
        const Rule& r = rules_[source];
        if (r.none) {
            return false;
        }
        if (draw < r.probability) {
            out = r.target;
            return true;
        }
        return false;
    }

private:
    struct Rule {
        bool       none;        /* true = nao gera filha */
        Department target;
        double     probability;
    };
    Rule rules_[DEPT_COUNT];
};

#endif /* HOTEL_SPAWN_RULES_HPP */
