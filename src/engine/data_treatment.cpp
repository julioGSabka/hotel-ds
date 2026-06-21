#include "data_treatment.hpp"

namespace DataTreatment {

bool isValid(const Task* t) {
    if (t == nullptr) return false;
    if (t->priority < 1 || t->priority > 5) return false; /* prioridade fora da faixa */
    if (t->exec_time_sec <= 0) return false;              /* duracao impossivel */
    return true;
}

/* Valores padrao para a estrategia CORRECT: prioridade mediana (3) e um
 * tempo de execucao tipico (180s). Escolhidos por serem "neutros" - nao
 * privilegiam nem penalizam a tarefa corrigida. */
static void corrige(Task* t) {
    if (t->priority < 1 || t->priority > 5) t->priority = 3;
    if (t->exec_time_sec <= 0) t->exec_time_sec = 180;
    t->corrupted = 0; /* tratada */
}

std::vector<Task*> apply(const std::vector<Task*>& tasks, Strategy s,
                         Report& report,
                         std::vector<Task*>* quarantineOut) {
    report.total = (int)tasks.size();
    report.detected = 0;
    report.corrected = 0;
    report.discarded = 0;
    report.quarantined = 0;
    report.falseDetections = 0;
    report.missed = 0;

    std::vector<Task*> limpo;
    limpo.reserve(tasks.size());

    for (Task* t : tasks) {
        bool valido = isValid(t);

        /* Metricas de qualidade da deteccao, cruzando com a flag do gerador. */
        if (!valido && !t->corrupted) report.falseDetections++;
        if (valido && t->corrupted)   report.missed++;

        if (valido) {
            limpo.push_back(t); /* dado bom segue direto */
            continue;
        }

        /* Tarefa invalida: aplica a estrategia escolhida. */
        report.detected++;
        switch (s) {
            case Strategy::DISCARD:
                report.discarded++;
                /* nao entra em 'limpo' */
                break;
            case Strategy::CORRECT:
                corrige(t);
                report.corrected++;
                limpo.push_back(t);
                break;
            case Strategy::QUARANTINE:
                report.quarantined++;
                if (quarantineOut != nullptr) {
                    quarantineOut->push_back(t);
                }
                break;
        }
    }

    return limpo;
}

} /* namespace DataTreatment */
