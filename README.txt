dedRadio v2.0.1-dedtype.2 — PRE-RELEASE
Fork de Spotify Radio por dedtype. Proyecto original: Alex Guale Muñoz y colaboradores.

ESPAÑOL

dedRadio utiliza la estación WKTT para reproducir Spotify de escritorio,
YouTube Music mediante YTMDesktop y música local. El título y el artista se
actualizan en la rueda nativa. Esta versión incluye compatibilidad con
LarpMoreBetter 0.7.0-experimental sin desactivar TTAS Lock, MPMC Pause ni
DIV-free Frameheap, y recuperación de título/artista para registros grandes de
metadatos de YT Music. Los controles y el audio espacial de vehículos, auriculares
y parlantes se conservan de Spotify Radio v2.0.1. Esta revisión añade aislamiento
automático de la salida dedicada de Spotify o YTMDesktop para evitar que la
reproducción directa se oiga junto a la radio capturada.

El instalador dedRadio-Setup-v2.0.1-dedtype.2.exe incluye su propio runtime.
Requiere Windows x64, un runner con ViceHook o VISE y recursos originales
admitidos. El EXE no está firmado; verifica su SHA-256 con SHA256SUMS.txt antes
de ejecutarlo. Cierra el runner y sus auxiliares para instalar, cambiar la fuente
o migrar entre cargadores. Escoge un cargador explícitamente cuando ambos estén
disponibles. Mantén las optimizaciones de LMB activadas.

- Spotify de escritorio: reproduce en «Este equipo» y usa una salida alternativa
  dedicada. Con AutoIsolateSource=1, dedRadio la silencia mientras está activo y
  restaura su estado al terminar. Mantén el runner en su salida normal.
- YTMDesktop: usa la aplicación de escritorio y asígnala manualmente a una salida
  alternativa dedicada. Con AutoIsolateSource=1, dedRadio la aísla y restaura;
  si se bloquea o desactivas la opción, silencia manualmente solo esa salida.
  No admite pestañas del navegador.
- Música local: selecciona una carpeta. Media Foundation admite MP3, FLAC, WAV,
  M4A, AAC y WMA según los códecs disponibles. No necesita Internet, Spotify ni
  una salida alternativa.

Los controles J/L y Cuadrado-X/Círculo-B actúan en la rueda con la estación
seleccionada y resaltada; Ctrl+Alt+K alterna reproducción y pausa. Son
experimentales, pueden responder tarde o fallar y se configuran en
SpotifyRadio.ini. Pueden ocurrir cortes o fallos de inicio según el dispositivo,
runner, compilación del juego o fuente.

Usa el mismo instalador para actualizar o desinstalar. Conserva el INI y los
respaldos originales verificados; no borres ViceHook, VISE ni otros mods.
[Compatibility] SpinlockCompatibility=Auto acepta el trazado original o el de
LMB 0.7.0 validado; StockOnly exige el original. Las compilaciones no reconocidas
se rechazan con diagnóstico.

La verificación en juego anterior cubrió LarpMoreBetter 0.7.0-experimental con
ViceHook 0.13.0 y YTMDesktop: estación, audio, título y artista en la rueda
nativa. La captura real muestra YT MUSIC RADIO / FOREVER YOUNG / ALPHAVILLE.
El aislamiento automático nuevo pasó pruebas reales de extremo, captura,
desactivación y recuperación tras terminación forzada con el comprobador
reconstruido; aún no se confirmó en el juego con el auxiliar de producción.
VISE se compiló y pasó pruebas unitarias básicas, sin sesión de juego en vivo en
este fork; Spotify de escritorio y música local no se volvieron a probar en vivo.
Consulta README.md, CREDITS.md, INSTALL.txt y docs/Verification-v2.0.1-dedtype.2.md.

GPL-3.0-or-later. Fork independiente, no una release oficial de upstream. Se
conservan los créditos y las licencias originales. Linux y Proton quedan pendientes.

ENGLISH

dedRadio uses the WKTT station for Spotify desktop, YouTube Music through
YTMDesktop, and local music. Title and artist update in the native radio wheel.
This pre-release adds compatibility with LarpMoreBetter 0.7.0-experimental while
leaving TTAS Lock, MPMC Pause and DIV-free Frameheap enabled, plus title/artist
recovery for large YT Music metadata registries. Upstream vehicle spatial audio,
headphone and speaker behavior is retained from Spotify Radio v2.0.1. This
revision adds automatic isolation of Spotify's or YTMDesktop's dedicated output
endpoint so the source's direct playback does not remain audible alongside the
captured radio.

dedRadio-Setup-v2.0.1-dedtype.2.exe includes its own runtime. It requires Windows
x64, a runner with ViceHook or VISE, and supported original game resources. The
EXE is NOT code-signed; verify its SHA-256 against SHA256SUMS.txt before running.
Close the runner and its helpers before installing, switching sources or changing
loaders. Choose a loader explicitly when both are available. Keep LMB's
optimizations enabled.

- Spotify desktop: play on This computer and assign Spotify to a dedicated
  alternate output. With AutoIsolateSource=1, dedRadio isolates it while active
  and restores it on release. Keep the runner on its normal output.
- YTMDesktop: use the desktop app and manually assign it to a dedicated alternate
  output. With AutoIsolateSource=1, dedRadio isolates and restores it; if that is
  blocked or disabled, manually mute only the dedicated endpoint. Browser tabs
  are unsupported.
- Local music: choose a folder. Media Foundation can decode MP3, FLAC, WAV,
  M4A, AAC and WMA when the appropriate codec is available. No Internet,
  Spotify or alternate output is required.

J/L and Square-X/Circle-B act in the wheel with the custom station selected and
highlighted; Ctrl+Alt+K toggles play and pause. Controls are experimental, can
miss an input or respond late, and can be changed in SpotifyRadio.ini. Brief
audio dropouts or startup failures may depend on device, runner, game build or
source.

Use the same installer to update or uninstall. Keep the INI and verified original
backups; do not remove ViceHook, VISE or other mods.
[Compatibility] SpinlockCompatibility=Auto accepts the stock layout or the fully
validated LMB 0.7.0 layout; StockOnly requires the stock path. Unknown builds are
rejected with diagnostics.

Earlier in-game verification covers LarpMoreBetter 0.7.0-experimental with
ViceHook 0.13.0 and YTMDesktop: station, audio, and native-wheel title/artist
display. The real screenshot shows YT MUSIC RADIO / FOREVER YOUNG / ALPHAVILLE.
The new automatic isolation passed live endpoint, capture, opt-out and forced-
termination recovery checks with the rebuilt checker, but has not yet been
confirmed in-game with the production helper. VISE was compiled and passed basic
unit smoke tests but had no live game session in this fork; Spotify desktop and
local music were not live re-tested. See README.md, CREDITS.md, INSTALL.txt and
docs/Verification-v2.0.1-dedtype.2.md.

GPL-3.0-or-later. Independent fork, not an official upstream release. Original
credits and licenses are retained. Linux and Proton support is deferred.
