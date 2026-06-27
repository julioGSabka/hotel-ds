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
    double neighborMeanExec;  /* media do exec_time dos vizinhos (local) */
    double neighborStdExec;   /* desvio-padrao do exec_time dos vizinhos */
    double zLocal;            /* (exec_alvo - media_local) / desvio_local */
    double zGlobal;           /* (exec_alvo - media_global) / desvio_global */
    double zscore;            /* max(|zLocal|, |zGlobal|) com sinal de zGlobal */
};

/* Analisa a tarefa 't' contra a arvore 'kd' (que deve conte-la ou nao).
 *  k            = numero de vizinhos para o z-score local.
 *  zThreshold   = limiar para flagar outlier.
 *  globalMean   = media global de exec_time (use -1 para ignorar).
 *  globalStd    = desvio global de exec_time (use -1 para ignorar).
 *
 * O score final e max(|zLocal|, |zGlobal|). Isso resolve o problema de
 * dados uniformes onde zLocal fica proximo de 0 para todos os pontos
 * (vizinhos sempre tem exec_time quase identico pelo dominio da escala
 * do eixo exec na KD-Tree); zGlobal captura os extremos da distribuicao. */
Result analyze(KDTree* kd, const Task* t, int k, double zThreshold,
               double globalMean = -1.0, double globalStd = -1.0);

} /* namespace Outlier */

#endif /* HOTEL_OUTLIER_DETECTOR_HPP */
