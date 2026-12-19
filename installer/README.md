# dedRadio Setup

Instalador de **dedRadio v2.0.1-dedtype.2 (pre-release)** para Windows x64, fork independiente de Spotify Radio. El ejecutable de distribución es `dedRadioSetup.exe` durante la compilación y se adjunta a la release como `dedRadio-Setup-v2.0.1-dedtype.2.exe`. No tiene firma Authenticode; consulta `SHA256SUMS.txt` y las limitaciones en [la nota de versión](../docs/Release-v2.0.1-dedtype.2.md).

Abre el EXE, elige el idioma y confirma la ruta del runner. Si no aparece, usa **Examinar**. Elige **Instalar** para una copia limpia o **Actualizar** para conservar la configuración de una instalación gestionada. La carpeta del juego se puede elegir si falta `game-dir.txt`. El panel muestra ViceHook y VISE por separado. **Detección automática** se usa cuando hay un solo cargador apto. Si hay dos, elige uno de forma explícita. Para migrar, selecciona el otro y pulsa **Cambiar cargador**. La transacción reemplaza el adaptador gestionado y conserva el INI y los respaldos. Consulta la [guía bilingüe](../INSTALL.txt) para las tres fuentes.

Cierra el runner y reproduce una canción en Spotify de escritorio en **Este equipo** o en YTMDesktop. Pulsa **Configurar audio** para ver la salida principal de Windows, las alternativas y qué salida usa la aplicación. Asigna solo la aplicación de música a una salida alternativa dedicada, distinta de la predeterminada y de la salida del runner, y pulsa **Confirmar y probar**. El instalador comprueba la ruta, aísla automáticamente esa salida dedicada cuando `AutoIsolateSource=1` y reproduce unos tres segundos por la salida principal a volumen bajo mientras captura. La prueba exige que el silenciamiento de la salida de origen esté aplicado y verificado; si está desactivado o bloqueado devuelve un aviso y no lo presenta como éxito. No es una medición acústica con micrófono. Si prefieres gestionarlo a mano, escribe `AutoIsolateSource=0` bajo `[AudioRouting]` con el runner cerrado y silencia únicamente la salida dedicada. La música local reproduce directamente desde la carpeta elegida.

**Repetir prueba** comprueba la configuración actual. Puedes volver a **Configurar audio** y confirmar otra salida. Si la prueba previa suena pero el juego queda en silencio, cierra el runner después del intento y usa **Diagnosticar**. El JSON contiene estados, códigos y contadores, incluido el modo de aislamiento. Los nombres de canciones, rutas y nombres de dispositivos quedan fuera. **Desinstalar** retira dedRadio y restaura los recursos respaldados cuando se quita el último runner registrado y se verifican los respaldos. No elimines ViceHook, VISE, otros mods, partidas ni archivos originales del juego.

## Arquitectura

- **Interfaz.** Windows Forms sobre el .NET Framework de Windows. La ventana y el progreso permanecen activos mientras trabajan los procesos auxiliares. La aplicación opera con los permisos del usuario que la abre. La identidad visible es dedRadio, versión `2.0.1-dedtype.2`; los nombres de archivo gestionados se conservan por compatibilidad con actualizaciones y con el adaptador.
- **Motor.** Se incrustan Node.js x64 y el motor de instalación compilado y empaquetado desde el árbol actual. El adaptador de compilación añade consultas de estado, fases de progreso y verificación de audio. Las transacciones, la validación de hashes, la configuración de salida y las restauraciones siguen usando el motor existente.
- **Detección.** Busca instalaciones cerca del ejecutable, en ubicaciones habituales, en el registro de desinstalación y entre procesos LARP activos. Reconoce LARP y VODKA por nombre o metadatos PE y comprueba la estructura del loader. Las rutas no convencionales se pueden elegir manualmente.
- **Audio.** Un auxiliar de configuración incluido únicamente en el EXE reutiliza la inspección Core Audio y la activación WASAPI del código estable. La prueba usa el flujo real, limita la reproducción XAudio2 a unos segundos y se detiene si cambia la ruta. Con `AutoIsolateSource=1`, exige que el silenciamiento de la salida dedicada esté aplicado y verificado; si está desactivado o bloqueado devuelve el aviso 37 o 36 y no toca una salida no segura. El vigilante restaura el silencio original tras una terminación inesperada. La confirmación guarda solo la salida del mod en el INI. El auxiliar del juego se compila desde el mismo árbol de código.
- **Diagnóstico.** El exportador procesa expresiones acotadas sobre los últimos fragmentos de los registros de carga, ViceHook, metadatos y audio. El archivo exportado contiene un esquema fijo de valores técnicos y el resultado de la última prueba de esta ventana.
- **Distribución.** El EXE extrae los nombres permitidos a un directorio temporal aleatorio, ignora opciones externas de Node y lo elimina al salir. Incluye los binarios, el logo, las licencias y el runtime privado verificado de Node.js. Los runners, mod loaders, aplicaciones musicales y recursos originales del juego se obtienen por separado.

## Desarrollo y compilación

`Build.ps1` requiere Visual Studio con herramientas C++ x64, Windows SDK, .NET Framework y la copia oficial de Node.js que indica `third-party/Node-runtime.txt` (v26.15.0, SHA-256 `833569f1bb586ea2e7547383f02b5f1fc3fb70fd9204399c40625603c3794588`). Verifica el SHA-256 del runtime y compila desde el árbol actual. El usuario final abre únicamente el EXE.

Desde PowerShell en la raíz del repositorio:

```powershell
.\build.cmd
.\installer\Build.ps1 -Node C:\ruta\a\node.exe
<ruta-al-node-verificado> .\tools\verify-setup.mjs
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\installer\Verify.ps1 -GameFolder 'H:\ruta\a\juego\admitido'
```

`Build.ps1` produce `installer/dist/dedRadioSetup.exe`, ejecuta su autoprueba incrustada e imprime el SHA-256. `Build.ps1 -VerifyAudio` añade las pruebas de WASAPI, XAudio2 y reproducción local. `node tools/verify-setup.mjs` comprueba los dos cargadores, las protecciones y la recuperación transaccional con recursos simulados. El Node.js del entorno debe ser el binario oficial cuyo hash coincide con `Node-runtime.txt`; un `node.exe` de otra procedencia no satisface esa comprobación.

`Verify.ps1` utiliza copias de los dos recursos necesarios para ensayar instalación, actualización y desinstalación en `mods` y `bin/mods`. Reduce PATH para comprobar que el instalador usa su runtime privado. Los originales se leen desde `-GameFolder` y las operaciones se limitan a las copias. Se niega a continuar si detecta un runner o auxiliar activo; no cierra procesos del usuario. En la publicación de `v2.0.1-dedtype.1` esa prueba opcional quedó pendiente porque la sesión real seguía abierta. Consulta el [informe de verificación](../docs/Verification-v2.0.1-dedtype.1.md).
