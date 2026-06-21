#ifndef HOTEL_OUTLIER_DETECTOR_HPP
#define HOTEL_OUTLIER_DETECTOR_HPP

extern "C" {
#include "../core/task.h"
#include "../core/kdtree.h"
}

/* =============================================================
 *  outlier_detector.hpp - operacao analitica adicional #3 (Secao 8):
 *  deteccao de tarefas ATIPICAS (outliers) usando os k vizinhos mais
 *  proximos da KD-Tree.
 *
 *  Como funciona: cada tarefa e um ponto 2D (tempo de execucao x
 *  prioridade). Para uma tarefa-alvo, pegamos seus k vizinhos mais
 *  proximos (tarefas de perfil semelhante) e olhamos o tempo de
 *  execucao deles. Se o tempo da tarefa-alvo se desvia muito da media
 *  dos vizinhos (z-score alto), ela e flagada como atipica.
 *
 *  Uso pratico no hotel: detectar tarefas cujo tempo estimado destoa do
 *  esperado para tarefas parecidas - possivel erro de cadastro, tarefa
 *  excepcional, ou dado corrompido.
 *
 *  Esta e a camada que faltava sobre o kdtree_k_nearest do nucleo
 *  (ver Secao 8 do CONTEXTO_PROJETO.md).
 * ============================================================= */

namespace Outlier {

struct Result {
    bool   isOutlier;
    int    neighborsUsed;     /* quantos vizinhos efetivamente usados */
    double neighborMeanExec;  /* media do exec_time dos vizinhos */
    double neighborStdExec;   /* desvio-padrao do exec_time dos vizinhos */
    double zscore;            /* (exec_alvo - media) / desvio */
};

/* Analisa a tarefa 't' contra a arvore 'kd' (que deve conte-la ou nao).
 * k = nº de vizinhos; zThreshold = limiar de z-score para flagar.
 * Retorna isOutlier=false se nao houver vizinhos suficientes. */
Result analyze(KDTree* kd, const Task* t, int k, double zThreshold);

} /* namespace Outlier */

#endif /* HOTEL_OUTLIER_DETECTOR_HPP */
