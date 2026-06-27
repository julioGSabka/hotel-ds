# Instalação e execução

---

## Opção A — Executar os binários pré-compilados (Windows, sem instalar nada)

Os `.exe` já estão prontos na pasta `build\`. Basta um terminal com suporte ANSI
(Windows Terminal ou terminal integrado do VS Code — **não** o `cmd.exe` padrão).

### 1. Extraia o zip e abra o terminal na pasta do projeto

Clique com o botão direito dentro da pasta extraída → **"Abrir no Terminal"**
(ou abra o Windows Terminal e navegue até a pasta).

### 2. Execute

```
build\core_demo.exe              verificação das 10 estruturas (deve imprimir 38/38)
build\hotel_sim.exe              simulação completa + 3 análises
build\benchmark.exe              benchmarks → data\benchmark_results.csv + charts\
build\restriction_tests.exe      os 5 testes de restrição + charts\
build\dashboard.exe              painel de monitoramento em tempo real
```

**Modo stress (ideal para demonstração):**
```
build\dashboard.exe config\hotel_stress.cfg
```

**Snapshot estático do dia 15 (para o relatório):**
```
build\dashboard.exe config\hotel_stress.cfg --snapshot 15
```

### 3. Controles do dashboard

| Tecla | Ação |
|---|---|
| `ESPAÇO` | Pausar / Continuar |
| `+` | Dobrar a velocidade |
| `-` | Reduzir a velocidade |
| `q` | Sair |

### 4. Gráficos (benchmark e testes de restrição)

`benchmark.exe` e `restriction_tests.exe` chamam **gnuplot** para gerar os PNGs em
`charts\`. Se gnuplot não estiver no PATH os executáveis funcionam normalmente, mas
avisam que os gráficos não foram gerados.

Para instalar o gnuplot no Windows sem compilar o projeto:
1. Baixe o instalador em <https://www.gnuplot.info> (opção "Windows")
2. Durante a instalação, marque **"Add to PATH"**
3. Reabra o terminal e rode `gnuplot --version` para confirmar

---

## Opção B — Compilar do zero (MSYS2 + MinGW UCRT64)

### 1. Instale o MSYS2

Baixe e instale em <https://www.msys2.org>. Após a instalação, abra o terminal
**MSYS2 UCRT64** (não o MSYS2 padrão).

### 2. Instale as dependências de compilação

```bash
pacman -Syu
pacman -S --noconfirm \
    mingw-w64-ucrt-x86_64-gcc \
    mingw-w64-ucrt-x86_64-gnuplot \
    mingw-w64-ucrt-x86_64-ftxui
```

| Pacote | Para quê |
|---|---|
| `gcc` | Compilador C11 + C++17 |
| `gnuplot` | Geração de gráficos (chamado em runtime por benchmark e restriction_tests) |
| `ftxui` | Biblioteca do painel dashboard (linkada em tempo de compilação) |

### 3. Clone o repositório e compile

```bash
git clone <url-do-repositório>
cd hotel-ds-project
bash build.sh
```

O script gera em `build/`:

| Binário | O que faz |
|---|---|
| `core_demo.exe` | Smoke test das 10 estruturas (38/38 checks) |
| `hotel_sim.exe` | Simulação por eventos discretos + 3 operações analíticas |
| `benchmark.exe` | Curvas de escalabilidade → `data/` e `charts/` |
| `restriction_tests.exe` | 5 testes de restrição (R2, R9, R12, R18, R21) → `charts/` |
| `dashboard.exe` | Painel de monitoramento em tempo real (FTXUI) |

### 4. Verifique

```bash
./build/core_demo.exe        # deve terminar com 38/38 checks passaram
```

---

## Estrutura de pastas relevante

```
config/    hotel_config.cfg          parâmetros da simulação (editável sem recompilar)
           hotel_stress.cfg          cenário com poucos funcionários (bom para demo)
data/      benchmark_results.csv     gerado pelo benchmark.exe
charts/    *.png                     gráficos gerados por gnuplot
build/     *.exe                     binários compilados
```

---

## Problemas comuns

| Sintoma | Causa | Solução |
|---|---|---|
| As cores não aparecem no dashboard | Terminal sem suporte ANSI | Use Windows Terminal ou terminal do VS Code |
| `gnuplot nao encontrado no PATH` | gnuplot não instalado / não no PATH | Instale com `pacman` (MSYS2) ou baixe em gnuplot.info |
| `error: ftxui/...` ao compilar | FTXUI não instalada | `pacman -S mingw-w64-ucrt-x86_64-ftxui` |
| `libstdc++-6.dll not found` ao rodar | DLL do Git Bash conflitando | Abra o terminal MSYS2 UCRT64, não o do Git Bash |
| `config/hotel_config.cfg` não encontrado | Executável rodado de outra pasta | Rode sempre a partir da raiz do projeto |
