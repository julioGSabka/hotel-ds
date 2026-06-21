#ifndef HOTEL_SIMULATION_CLOCK_HPP
#define HOTEL_SIMULATION_CLOCK_HPP

/* =============================================================
 *  simulation_clock.hpp - relogio virtual da simulacao (header-only).
 *
 *  O processamento temporal do projeto e HIBRIDO (Secao 4): o dataset
 *  ja vem com os instantes de chegada (created_at), e a simulacao faz
 *  "replay" desses eventos. Este relogio guarda o tempo virtual atual
 *  e um fator de velocidade.
 *
 *  - No modo console (main.cpp), a simulacao e por eventos discretos:
 *    o tempo "salta" direto para o proximo evento via advanceTo().
 *  - Na GUI (passo futuro), 'speed' mapeia segundos reais -> segundos
 *    simulados, permitindo acelerar/desacelerar o replay com um slider.
 *
 *  Header-only por ser pequeno e usado em varios modulos.
 * ============================================================= */

class SimulationClock {
public:
    SimulationClock() : virtual_time_(0.0), speed_(1.0) {}

    double now() const { return virtual_time_; }

    /* Avanca o tempo virtual para 't' (nunca retrocede). */
    void advanceTo(double t) {
        if (t > virtual_time_) {
            virtual_time_ = t;
        }
    }

    /* Avanca o tempo virtual em 'dt' segundos simulados. */
    void advanceBy(double dt) {
        if (dt > 0.0) {
            virtual_time_ += dt;
        }
    }

    /* Converte uma duracao real (GUI) em duracao simulada. */
    double realToVirtual(double realSeconds) const {
        return realSeconds * speed_;
    }

    void   setSpeed(double s) { if (s > 0.0) speed_ = s; }
    double speed() const { return speed_; }

    void reset() { virtual_time_ = 0.0; }

private:
    double virtual_time_; /* tempo simulado atual, em segundos */
    double speed_;        /* fator de aceleracao (1.0 = tempo real) */
};

#endif /* HOTEL_SIMULATION_CLOCK_HPP */
