# =============================================================
#  install.ps1 - instala GCC/CMake no Windows via MSYS2
#  Execute como Administrador em PowerShell.
#  Uso: .\install.ps1
# =============================================================

$ErrorActionPreference = "Stop"

Write-Host ""
Write-Host "=== Instalador do Projeto Hotel DS ===" -ForegroundColor Cyan
Write-Host ""

# --- verifica se GCC ja esta instalado ---
$gccOk = $false
try {
    $v = & gcc --version 2>&1 | Select-Object -First 1
    if ($v -match "gcc") {
        Write-Host "[OK] GCC ja instalado: $v" -ForegroundColor Green
        $gccOk = $true
    }
} catch { }

if (-not $gccOk) {
    Write-Host "[...] GCC nao encontrado. Instalando via MSYS2..." -ForegroundColor Yellow

    # --- verifica se MSYS2 ja esta presente ---
    $msys2 = "C:\msys64"
    if (-not (Test-Path $msys2)) {
        Write-Host "[...] Baixando instalador do MSYS2..."

        $url      = "https://github.com/msys2/msys2-installer/releases/download/2024-01-13/msys2-x86_64-20240113.exe"
        $installer = "$env:TEMP\msys2-installer.exe"
        Invoke-WebRequest -Uri $url -OutFile $installer -UseBasicParsing
        Write-Host "[...] Executando instalador (siga as instrucoes na tela)..."
        Start-Process -FilePath $installer -ArgumentList "install", "--root", $msys2, "--confirm-command" -Wait
    } else {
        Write-Host "[OK] MSYS2 ja presente em $msys2" -ForegroundColor Green
    }

    # --- instala GCC e CMake via pacman ---
    Write-Host "[...] Instalando mingw-w64-ucrt-x86_64-gcc e cmake via pacman..."
    $pacman = "$msys2\usr\bin\bash.exe"
    & $pacman -lc "pacman -Sy --noconfirm mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake"

    # --- adiciona ucrt64/bin ao PATH do usuario ---
    $ucrt = "$msys2\ucrt64\bin"
    $currentPath = [Environment]::GetEnvironmentVariable("Path", "User")
    if ($currentPath -notlike "*$ucrt*") {
        [Environment]::SetEnvironmentVariable("Path", "$ucrt;$currentPath", "User")
        Write-Host "[OK] Adicionado ao PATH do usuario: $ucrt" -ForegroundColor Green
        Write-Host "     Abra um NOVO terminal para o PATH ter efeito." -ForegroundColor Yellow
    } else {
        Write-Host "[OK] $ucrt ja esta no PATH" -ForegroundColor Green
    }
}

# --- verifica cmake ---
$cmakeOk = $false
try {
    $cv = & cmake --version 2>&1 | Select-Object -First 1
    if ($cv -match "cmake") {
        Write-Host "[OK] CMake: $cv" -ForegroundColor Green
        $cmakeOk = $true
    }
} catch { }

if (-not $cmakeOk) {
    Write-Host "[AVISO] CMake nao encontrado no PATH. Use 'bash build.sh' como alternativa." -ForegroundColor Yellow
}

Write-Host ""
Write-Host "=== Proximos passos ===" -ForegroundColor Cyan
Write-Host "  1. Abra um NOVO terminal (para o PATH ser relido)"
Write-Host "  2. Navegue ate a pasta do projeto:  cd <caminho>\juliesd"
Write-Host "  3. Compile:  bash build.sh"
Write-Host "  4. Rode:     ./build/dashboard.exe config/hotel_stress.cfg"
Write-Host ""
