#ifndef HOTEL_SPAWN_RULES_HPP
#define HOTEL_SPAWN_RULES_HPP

#include <string>
#include <vector>
#include <random>
#include "config_loader.hpp"

extern "C" {
#include "../core/common.h"
}

/* =============================================================
 *  spawn_rules.hpp - regras de geracao de tarefas-filhas.
 *
 *  Cada departamento pode gerar filhas em MULTIPLOS destinos,
 *  cada um com sua propria probabilidade independente. O formato
 *  no .cfg e:
 *      spawn.<origem> = dest1:prob1,dest2:prob2,...
 *  ex.: spawn.servico_quarto = lavanderia:0.90,cozinha:0.40
 *
 *  Ao concluir uma tarefa, cada regra e sorteada independentemente.
 *  Se mais de uma disparar, um destino e escolhido ao acaso entre
 *  os vencedores (geramos no maximo uma filha por tarefa).
 * ============================================================= */

class SpawnRules {
public:
    void loadFromConfig(const ConfigLoader& cfg) {
        for (int d = 0; d < DEPT_COUNT; d++) {
            rules_[d].clear();

            std::string chave = std::string("spawn.") + department_name((Department)d);
            std::string valor = cfg.getString(chave, "");
            if (valor.empty()) continue;

            /* percorre segmentos separados por virgula: "dest:prob,dest:prob,..." */
            size_t pos = 0;
            while (pos < valor.size()) {
                size_t fim = valor.find(',', pos);
                if (fim == std::string::npos) fim = valor.size();
                std::string seg = valor.substr(pos, fim - pos);
                pos = fim + 1;

                size_t sep = seg.find(':');
                if (sep == std::string::npos) continue;

                std::string alvo = seg.substr(0, sep);
                std::string prob = seg.substr(sep + 1);

                if (alvo == "nenhum") break; /* sem filhas para este depto */

                Department td = department_from_name(alvo.c_str());
                if (td == DEPT_COUNT) continue;

                double p = 0.0;
                try { p = std::stod(prob); } catch (...) { continue; }
                if (p <= 0.0) continue;

                rules_[d].push_back({td, p});
            }
        }
    }

    /* Decide se uma tarefa do depto 'source' gera filha e em qual destino.
     * Cada regra e sorteada independentemente; se varias dispararem, uma e
     * escolhida ao acaso. Retorna true e preenche 'out' se houver filha. */
    bool maybeSpawn(Department source, std::mt19937& rng, Department& out) const {
        if (source < 0 || source >= DEPT_COUNT || rules_[source].empty())
            return false;

        std::uniform_real_distribution<double> d01(0.0, 1.0);
        std::vector<Department> candidatos;
        for (const Rule& r : rules_[source]) {
            if (d01(rng) < r.probability)
                candidatos.push_back(r.target);
        }
        if (candidatos.empty()) return false;

        std::uniform_int_distribution<int> pick(0, (int)candidatos.size() - 1);
        out = candidatos[pick(rng)];
        return true;
    }

private:
    struct Rule {
        Department target;
        double     probability;
    };
    std::vector<Rule> rules_[DEPT_COUNT];
};

#endif /* HOTEL_SPAWN_RULES_HPP */
