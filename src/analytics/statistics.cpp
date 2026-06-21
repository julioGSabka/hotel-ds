#include "statistics.hpp"

#include <cmath>

namespace Statistics {

std::vector<DeptStats> computeByDepartment(const std::vector<Task*>& tasks) {
    std::vector<DeptStats> res((size_t)DEPT_COUNT);

    /* Inicializa um acumulador por departamento. */
    std::vector<double> soma((size_t)DEPT_COUNT, 0.0);
    std::vector<double> somaQuad((size_t)DEPT_COUNT, 0.0);
    for (int d = 0; d < DEPT_COUNT; d++) {
        res[d].dept = (Department)d;
        res[d].count = 0;
        res[d].corruptedSkipped = 0;
        res[d].meanExec = 0.0;
        res[d].stdExec = 0.0;
        for (int p = 0; p <= 5; p++) {
            res[d].priorityHist[p] = 0;
        }
    }

    /* Uma unica passada acumulando soma e soma dos quadrados (para o
     * desvio-padrao por formula de variancia em O(n) e O(1) de memoria). */
    for (Task* t : tasks) {
        if (t == nullptr) continue;
        int d = (int)t->department;
        if (d < 0 || d >= DEPT_COUNT) continue;

        if (t->corrupted) {
            res[d].corruptedSkipped++;
            continue; /* dado invalido nao entra na estatistica */
        }

        double x = (double)t->exec_time_sec;
        soma[d] += x;
        somaQuad[d] += x * x;
        res[d].count++;

        int p = t->priority;
        if (p >= 1 && p <= 5) {
            res[d].priorityHist[p]++;
        }
    }

    for (int d = 0; d < DEPT_COUNT; d++) {
        int n = res[d].count;
        if (n > 0) {
            double media = soma[d] / n;
            res[d].meanExec = media;
            /* variancia populacional = E[x^2] - (E[x])^2, com guarda contra
             * valor levemente negativo por erro de ponto flutuante. */
            double var = (somaQuad[d] / n) - (media * media);
            if (var < 0.0) var = 0.0;
            res[d].stdExec = std::sqrt(var);
        }
    }

    return res;
}

} /* namespace Statistics */
