#!/usr/bin/env bash
# =============================================================
#  pack.sh - gera o zip de distribuicao do projeto.
#
#  Inclui os .exe ja compilados (linkagem estatica = funcionam
#  em qualquer Windows 10/11 sem instalar nada).
#  Exclui apenas: .git/ e arquivos objeto (.o) temporarios.
#
#  Uso: bash pack.sh
#  Saida: ../hotel_ds_project.zip
# =============================================================
set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
NOME="hotel_ds_project"
SAIDA="$(dirname "$SCRIPT_DIR")/${NOME}.zip"

# Garante que os binarios estao atualizados antes de empacotar
echo "[...] Compilando binarios atualizados..."
cd "$SCRIPT_DIR"
bash build.sh

echo ""
echo "[...] Empacotando em: $SAIDA"

cd "$(dirname "$SCRIPT_DIR")"

rm -f "$SAIDA"

zip -r "$SAIDA" "$(basename "$SCRIPT_DIR")" \
    --exclude "$(basename "$SCRIPT_DIR")/.git/*" \
    --exclude "$(basename "$SCRIPT_DIR")/.git" \
    --exclude "$(basename "$SCRIPT_DIR")/build/*.o" \
    --exclude "$(basename "$SCRIPT_DIR")/install.ps1" \
    --exclude "$(basename "$SCRIPT_DIR")/install.sh"

echo "[OK] Arquivo criado: $SAIDA"
echo "     Tamanho: $(du -sh "$SAIDA" | cut -f1)"
echo ""
echo "  Quem receber o zip:"
echo "    1. Extrai a pasta"
echo "    2. Clica duas vezes em rodar.bat   (menu interativo)"
echo "    3. OU abre o terminal e roda:"
echo "         build\\dashboard.exe config\\hotel_stress.cfg"
