#!/usr/bin/env bash
# =============================================================
#  install.sh - instala GCC/CMake no Linux, macOS ou Windows/MSYS2.
#  Detecta o sistema e usa o gerenciador de pacotes adequado.
#  Uso: bash install.sh
# =============================================================
set -e

echo ""
echo "=== Instalador do Projeto Hotel DS ==="
echo ""

# --- detecta se GCC ja esta disponivel ---
if command -v gcc &>/dev/null; then
    echo "[OK] GCC ja instalado: $(gcc --version | head -1)"
    GCC_OK=1
else
    GCC_OK=0
fi

# --- detecta o sistema ---
OS="$(uname -s)"
case "$OS" in
    Linux*)
        if command -v apt &>/dev/null; then
            PKG="apt"
        elif command -v dnf &>/dev/null; then
            PKG="dnf"
        elif command -v pacman &>/dev/null; then
            PKG="pacman"
        else
            echo "[ERRO] Gerenciador de pacotes nao reconhecido. Instale GCC manualmente."
            exit 1
        fi
        ;;
    Darwin*)
        PKG="brew"
        ;;
    MINGW*|MSYS*|CYGWIN*)
        PKG="pacman_win"
        ;;
    *)
        echo "[AVISO] Sistema nao reconhecido ($OS). Tentando com pacman..."
        PKG="pacman_win"
        ;;
esac

# --- instala se necessario ---
if [ "$GCC_OK" -eq 0 ]; then
    echo "[...] Instalando compilador para $OS (usando $PKG)..."
    case "$PKG" in
        apt)
            sudo apt update && sudo apt install -y build-essential cmake
            ;;
        dnf)
            sudo dnf install -y gcc gcc-c++ cmake make
            ;;
        pacman)
            sudo pacman -Sy --noconfirm gcc cmake make
            ;;
        brew)
            if ! command -v brew &>/dev/null; then
                echo "[ERRO] Homebrew nao encontrado. Instale em https://brew.sh e rode novamente."
                exit 1
            fi
            xcode-select --install 2>/dev/null || true
            brew install cmake
            ;;
        pacman_win)
            # MSYS2 — instala toolchain UCRT64
            pacman -Sy --noconfirm mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake
            ;;
    esac
fi

# --- verifica cmake ---
if command -v cmake &>/dev/null; then
    echo "[OK] CMake: $(cmake --version | head -1)"
else
    echo "[AVISO] CMake nao encontrado. Usando 'bash build.sh' como metodo de build."
fi

# --- compila o projeto automaticamente ---
echo ""
echo "[...] Compilando o projeto..."
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$SCRIPT_DIR"
bash build.sh

echo ""
echo "=== Instalacao e compilacao concluidas! ==="
echo ""
echo "  Rode agora:"
echo "    ./build/dashboard.exe config/hotel_stress.cfg   # demo ao vivo"
echo "    ./build/core_demo.exe                            # 38/38 checks"
echo "    ./build/hotel_sim.exe                            # simulacao completa"
echo ""
