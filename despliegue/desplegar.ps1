<#
.SYNOPSIS
    Compila y despliega nitr0sd en la Raspberry Pi, desde Windows.

.DESCRIPTION
    Equivalente de desplegar.sh para PowerShell. Detecta la arquitectura de la
    Pi por SSH y compila cruzado la que toque, así que resuelve Q12 por el
    camino en vez de preguntarla.

    Necesita: Go instalado, y el cliente OpenSSH de Windows (ssh y scp), que
    viene de serie en Windows 10 y 11.

.EXAMPLE
    .\desplegar.ps1 pi@nitr0s.local
#>
param(
    [Parameter(Mandatory = $true, Position = 0)]
    [string]$Destino
)

$ErrorActionPreference = 'Stop'
$Raiz = Split-Path -Parent (Split-Path -Parent $PSCommandPath)

function Requiere($cmd, $comoInstalar) {
    if (-not (Get-Command $cmd -ErrorAction SilentlyContinue)) {
        throw "falta '$cmd'. $comoInstalar"
    }
}
Requiere 'go'  'Instala Go desde https://go.dev/dl/ y abre una consola nueva.'
Requiere 'ssh' 'Activa el cliente OpenSSH: Configuración > Aplicaciones > Caracteristicas opcionales.'
Requiere 'scp' 'Viene con el cliente OpenSSH de Windows.'

Write-Host "== arquitectura de la Pi ==" -ForegroundColor Cyan
$Arco = (ssh $Destino 'uname -m').Trim()
if ($LASTEXITCODE -ne 0) { throw "no se pudo conectar por SSH a $Destino" }

switch ($Arco) {
    'aarch64' { $GoArch = 'arm64'; $GoArm = '';  $Suf = 'arm64' }
    'armv7l'  { $GoArch = 'arm';   $GoArm = '7'; $Suf = 'armv7' }
    'armv6l'  { $GoArch = 'arm';   $GoArm = '6'; $Suf = 'armv6' }
    default   { throw "arquitectura no contemplada: $Arco" }
}
Write-Host "$Arco -> GOARCH=$GoArch $(if ($GoArm) { "GOARM=$GoArm" })"

Write-Host "== compilando ==" -ForegroundColor Cyan
$Salida = Join-Path $env:TEMP "nitr0sd-$Suf"
Push-Location (Join-Path $Raiz 'servidor')
try {
    # Se guardan y se restauran: dejar GOOS=linux puesto rompería cualquier
    # otra cosa que compiles en esta misma consola después.
    $viejo = @{ GOOS = $env:GOOS; GOARCH = $env:GOARCH; GOARM = $env:GOARM; CGO = $env:CGO_ENABLED }
    $env:CGO_ENABLED = '0'
    $env:GOOS = 'linux'
    $env:GOARCH = $GoArch
    $env:GOARM = $GoArm
    go build -trimpath -ldflags="-s -w" -o $Salida ./cmd/nitr0sd
    if ($LASTEXITCODE -ne 0) { throw "la compilación falló" }
} finally {
    $env:GOOS = $viejo.GOOS; $env:GOARCH = $viejo.GOARCH
    $env:GOARM = $viejo.GOARM; $env:CGO_ENABLED = $viejo.CGO
    Pop-Location
}
$MB = [math]::Round((Get-Item $Salida).Length / 1MB, 1)
Write-Host "$Salida  $MB MB"

Write-Host "== copiando ==" -ForegroundColor Cyan
$Unidad = Join-Path $Raiz 'despliegue\nitr0sd.service'
$Inst   = Join-Path $Raiz 'despliegue\instalar.sh'
# El aparato para el móvil viaja con el servidor: el .wasm está en el
# repositorio para que no haga falta un compilador de C en Windows.
$Html   = Join-Path $Raiz 'firmware\wasm\aparato.html'
$Wasm   = Join-Path $Raiz 'firmware\wasm\aparato.wasm'
$Alta   = Join-Path $Raiz 'despliegue\nitr0s-alta'
$Copia  = Join-Path $Raiz 'despliegue\nitr0s-copia'
$Firm   = Join-Path $Raiz 'despliegue\nitr0s-firmware'
scp $Salida $Unidad $Inst $Alta $Copia $Firm $Html $Wasm "${Destino}:~/"
if ($LASTEXITCODE -ne 0) { throw "la copia falló" }

Write-Host "== instalando ==" -ForegroundColor Cyan
# dos2unix sobre la marcha: si Git te ha dejado finales CRLF en instalar.sh,
# la Pi no lo ejecuta y el error que da no se parece en nada a la causa.
$nombreBin = Split-Path -Leaf $Salida
ssh -t $Destino "sed -i 's/\r$//' ~/instalar.sh ~/nitr0s-alta ~/nitr0s-copia ~/nitr0s-firmware && chmod +x ~/instalar.sh && sudo ~/instalar.sh ~/$nombreBin"
if ($LASTEXITCODE -ne 0) { throw "la instalación falló" }

Write-Host ""
Write-Host "listo. Siguiente: crear el usuario de la consola y dar de alta el aparato," -ForegroundColor Green
Write-Host "como explica despliegue/primera-vez.md pasos 6 y 7." -ForegroundColor Green
