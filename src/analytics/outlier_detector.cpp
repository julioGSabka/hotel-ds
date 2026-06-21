#include "outlier_detector.hpp"

#include <vector>
#include <cmath>

/* Valor usado como z-score "infinito" quando os vizinhos sao todos iguais
 * (desvio padrao = 0). Indica certeza de outlier sem divisao por zero. */
static const double ZSCORE_INFINITO = 1e9;

namespace Outlier {

Result analyze(KDTree* kd, const Task* t, int k, double zThreshold) {
    Result r;
    r.isOutlier = false;
    r.neighborsUsed = 0;
    r.neighborMeanExec = 0.0;
    r.neighborStdExec = 0.0;
    r.zscore = 0.0;

    if (kd == nullptr || t == nullptr || k < 1) {
        return r;
    }

    /* Pedimos k+1 vizinhos porque o mais proximo tende a ser a propria
     * tarefa (distancia 0) quando ela ja esta na arvore; vamos descarta-la
     * pelo id para nao enviesar a media com o proprio valor. */
    int kq = k + 1;
    std::vector<Task*> viz((size_t)kq);
    std::vector<double> dist((size_t)kq);

    double px = (double)t->exec_time_sec;
    double py = (double)t->priority;
    int got = kdtree_k_nearest(kd, px, py, kq, viz.data(), dist.data());

    /* Acumula media e desvio do exec_time dos vizinhos (exceto a propria
     * tarefa). */
    double soma = 0.0, somaQuad = 0.0;
    int n = 0;
    for (int i = 0; i < got; i++) {
        if (viz[(size_t)i] == nullptr) continue;
        if (viz[(size_t)i]->id == t->id) continue; /* descarta a si mesma */
        if (n >= k) break;                          /* usa no maximo k */
        double x = (double)viz[(size_t)i]->exec_time_sec;
        soma += x;
        somaQuad += x * x;
        n++;
    }

    if (n < 1) {
        return r; /* sem vizinhos suficientes para julgar */
    }

    double media = soma / n;
    double var = (somaQuad / n) - (media * media);
    if (var < 0.0) var = 0.0;
    double desvio = std::sqrt(var);

    r.neighborsUsed = n;
    r.neighborMeanExec = media;
    r.neighborStdExec = desvio;

    double diff = (double)t->exec_time_sec - media;
    if (desvio < 1e-9) {
        /* Vizinhos todos iguais: qualquer diferenca relevante e atipica.
         * Usamos 1s como ruido minimo para nao flagar diferencas irrisorias. */
        r.zscore = (std::fabs(diff) > 1.0) ? (diff > 0 ? ZSCORE_INFINITO : -ZSCORE_INFINITO) : 0.0;
    } else {
        r.zscore = diff / desvio;
    }

    r.isOutlier = std::fabs(r.zscore) > zThreshold;
    return r;
}

} /* namespace Outlier */
