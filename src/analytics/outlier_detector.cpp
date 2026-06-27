#include "outlier_detector.hpp"

#include <vector>
#include <cmath>

namespace Outlier {

Result analyze(KDTree* kd, const Task* t, int k, double zThreshold,
               double globalMean, double globalStd) {
    Result r{};
    r.isOutlier = false;

    if (kd == nullptr || t == nullptr || k < 1) return r;

    /* Pedimos k+1 vizinhos: o mais proximo tende a ser a propria tarefa
     * (distancia 0), que descartamos pelo id. */
    int kq = k + 1;
    std::vector<Task*> viz((size_t)kq);
    std::vector<double> dist((size_t)kq);

    double px = (double)t->exec_time_sec;
    double py = (double)t->priority;
    int got = kdtree_k_nearest(kd, px, py, kq, viz.data(), dist.data());

    /* --- Z-score LOCAL: media/desvio dos k vizinhos --- */
    double soma = 0.0, somaQuad = 0.0;
    int n = 0;
    for (int i = 0; i < got; i++) {
        if (viz[(size_t)i] == nullptr) continue;
        if (viz[(size_t)i]->id == t->id) continue;
        if (n >= k) break;
        double x = (double)viz[(size_t)i]->exec_time_sec;
        soma    += x;
        somaQuad += x * x;
        n++;
    }

    r.neighborsUsed = n;

    if (n >= 1) {
        double media = soma / n;
        double var   = std::max(0.0, somaQuad / n - media * media);
        double desvio = std::sqrt(var);

        r.neighborMeanExec = media;
        r.neighborStdExec  = desvio;

        double diff = px - media;
        if (desvio < 1e-9) {
            /* Todos os vizinhos tem exec identico: qualquer diferenca > 1s
             * e anomalia certa (sem divisao por zero). */
            r.zLocal = (std::fabs(diff) > 1.0) ? (diff > 0 ? 1e9 : -1e9) : 0.0;
        } else {
            r.zLocal = diff / desvio;
        }
    }

    /* --- Z-score GLOBAL: tarefa vs. distribuicao completa ---
     * Necessario porque a KD-Tree usa (exec_time, priority) com escalas
     * muito diferentes (range exec=420 >> range prio=4), tornando o
     * z-score local insensivel: vizinhos sempre tem exec quase identico.
     * O z-score global captura os extremos da distribuicao. */
    if (globalStd > 1e-9) {
        r.zGlobal = (px - globalMean) / globalStd;
    }

    /* Score final: prevalece o maior em valor absoluto. */
    if (std::fabs(r.zGlobal) > std::fabs(r.zLocal)) {
        r.zscore = r.zGlobal;
    } else {
        r.zscore = r.zLocal;
    }

    r.isOutlier = std::fabs(r.zscore) > zThreshold;
    return r;
}

} /* namespace Outlier */
