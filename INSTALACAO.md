# Como rodar o projeto

Não é necessário instalar nada. Os executáveis já estão prontos na pasta `build\`.

---

## Passo 1 — Extraia o zip

Extraia o arquivo `hotel_ds_project.zip` em qualquer pasta.

## Passo 2 — Abra o terminal na pasta do projeto

Dentro da pasta extraída, clique com o botão direito em uma área vazia e escolha
**"Abrir no Terminal"** (ou abra o Windows Terminal / PowerShell e navegue até a pasta).

## Passo 3 — Rode

**Demo ao vivo (recomendado para apresentação):**
```
build\dashboard.exe config\hotel_stress.cfg
```

**Snapshot estático do dia 15 (para print no relatório):**
```
build\dashboard.exe config\hotel_stress.cfg --snapshot 15
```

**Outros executáveis:**
```
build\core_demo.exe          verificação das 12 estruturas (deve imprimir 38/38)
build\hotel_sim.exe          simulação completa + 3 análises
build\benchmark.exe          benchmarks → grava data\benchmark_results.csv
build\restriction_tests.exe  os 5 testes de restrição
```

---

## Controles do dashboard

| Tecla | Ação |
|---|---|
| `ESPAÇO` | Pausar / Continuar |
| `+` | Dobrar a velocidade |
| `-` | Reduzir a velocidade |
| `q` | Sair |

---

## As cores não aparecem?

Use o **Windows Terminal** (já vem instalado no Windows 11) ou o terminal integrado
do VS Code. O prompt de comando padrão (`cmd.exe`) não suporta cores ANSI.

---

## Quer recompilar do zero?

Instale o **MSYS2** (<https://www.msys2.org>), abra o terminal MSYS2 UCRT64 e rode:

```bash
pacman -S --noconfirm mingw-w64-ucrt-x86_64-gcc
bash build.sh
```
