# D2R Mobile

> **Acerca de esta rama.** Este repositorio es una continuación independiente, solo para Android, de la rama de Android de [jhaizhou-ops/d2r-mobile](https://github.com/jhaizhou-ops/d2r-mobile), **basada en la versión 2.3.8 de ese proyecto**. El motor del juego, la capa de gráficos NVN-a-Vulkan, los controles táctiles y casi todo el trabajo de jugabilidad pertenecen a los autores de la rama original y sus colaboradores (consulta [Agradecimientos](#agradecimientos)); esta rama mantiene ese trabajo bajo la misma licencia MIT y toma su propio camino en el empaquetamiento. Las versiones se reinician en **0.1.0** aquí; la actual es **0.2.0**.
>
> **Lo que esta rama cambia**
>
> - **El juego se prepara en el teléfono.** Ya no necesitas una computadora, Python, .NET, adb o un instalador USB. La aplicación te pide tu propio `prod.keys` y la carpeta con tus archivos `.nsp` base y actualización, luego extrae, convierte e instala el juego por sí sola, en aproximadamente 15–20 minutos en un Retroid Pocket Flip 2.
> - **Seguro por diseño.** Tus claves y paquetes solo se leen; la copia de trabajo de las claves se borra cuando finaliza el trabajo, y una ejecución cancelada o interrumpida no deja nada (una instalación de nueva generación con recuperación de fallos). Después puedes eliminar las claves y paquetes del teléfono. Desinstalar la aplicación elimina todo lo que creó.
> - **Solo Android.** Los puertos de iOS, tvOS, macOS y HarmonyOS, sus herramientas y los antiguos instaladores de escritorio se eliminaron para mantener el árbol pequeño y enfocado.
> - **Nueva ID de aplicación, paquete, icono y pantalla de configuración.** `com.lovish.d2rmobile`, por lo que se instala junto a la aplicación de la rama original y no comparte sus datos.
>
> **Cómo usarlo** (la guía completa está en [docs/ANDROID.md](docs/ANDROID.md))
>
> 1. Copia tu propio `prod.keys` y los archivos `.nsp` base y actualización del juego de Switch (con Reign of the Warlock, versión 1.0.34.0 o 1.0.35.0) al teléfono, junto con aproximadamente 28 GB de espacio libre mientras funciona (aproximadamente 6,3 GB permanecen en uso después).
> 2. Instala el APK, ábrelo, toca **Select prod.keys** y **Select game folder**, luego **Prepare the game**. Mantén el teléfono cargado; una notificación muestra el progreso y tiene un botón Cancelar.
> 3. Cuando diga *The game is ready.*, toca **Start game**. Los lanzamientos posteriores van directamente al juego.
>
> **Estado.** La versión 0.2.0 se ha probado en un dispositivo (Retroid Pocket Flip 2, Android 13). No se ha probado en Android 15/16 (donde el sistema limita cuánto tiempo puede ejecutarse un servicio de sincronización de datos, lo que podría detener una preparación muy lenta) ni en dispositivos de página de 16 KiB. Los APK de lanzamiento se firman con la clave propia de esta rama, por lo que no pueden actualizar la aplicación de la rama original o una compilación de depuración (desinstala primero; los guardados están en el almacenamiento de la aplicación). Las capturas de pantalla más abajo son de la rama original. Los componentes de terceros se enumeran en [NOTICE](NOTICE).

**Una capa de compatibilidad de código abierto para Android que ejecuta Diablo II: Resurrected con la expansión Reign of the Warlock.** El mismo programa del juego se ejecuta de forma nativa en teléfonos Android ARM64, con los gráficos reimplementados sobre Vulkan; en un teléfono con Snapdragon 8+ Gen 1, el campamento y los combates de la Guarida del Mal y del Nivel de las Vacas van a una mediana de 60 fps. Esta es una versión móvil pulida para jugar a diario, desde tu primer personaje hasta el contenido de fin de juego.

Plataformas: Teléfonos Android (ARM64, Android 12 o posterior, Vulkan 1.1) · Versión del juego: edición de Switch con Reign of the Warlock, 1.0.34.0 (corresponde a la versión de PC 3.3.94012) · Español / English / 中文 / Русский / 한국어 · Licencia: MIT · **Aporta tus propios archivos del juego**

Versión del juego: soporte completo para la última edición de Switch, la **1.0.35.0** (versión de PC 3.4.95035, contenido de la temporada 16); la **1.0.34.0** (PC 3.3.94012, temporada 15) sigue funcionando, y las herramientas distinguen ambas a partir de tus archivos del juego.

English: [README.md](README.md) · 中文: [README.zh-CN.md](README.zh-CN.md)

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/hero_en.jpg" width="100%" alt="El juego ocupando toda la pantalla de un dispositivo Android: Harrogath en dificultad Infierno, con el portal rojo a la Greater Rift">
</p>
<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_boss.jpg" width="49%" alt="Combate táctil con la barra de vida del jefe fija en la parte superior">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/android_fullscreen.jpg" width="49%" alt="Pantalla completa en dispositivo Android">
</p>

| 100% | 60 fps | aprox. 1 s | aprox. 3,8 W |
|:---:|:---:|:---:|:---:|
| La jugabilidad original, porque es el programa original | Estables, sin caídas una vez que el dispositivo se calienta | Del menú principal a una partida | Consumo de todo el dispositivo a 60 fps |

## Qué es y qué no es

**Es:**

- El propio programa aarch64 del juego, **ejecutándose directamente en el dispositivo**, sin CPU emulada. Los teléfonos Android ARM64 usan la misma arquitectura que el programa original; el código se ejecuta directamente bajo el kernel de Linux de Android, sin emulación. Todas las clases, todas las palabras rúnicas (Runewords), las zonas de terror (Terror Zones), los jefes, las reglas de botín y el desarrollo de las misiones son idénticos al original.
- Los servicios de plataforma que el juego espera —llamadas al sistema, sistema de archivos, API gráfica, audio, entrada— los proporciona un pequeño anfitrión (host) escrito para Android. La API gráfica está reimplementada por completo sobre Vulkan, sin ninguna capa de emulación en medio, y los shaders se traducen sin conexión a partir de los originales del juego.
- Un port pensado para teléfonos y llevado hasta el final: un esquema de control táctil completo, pantalla completa que se adapta a diversos tamaños de pantalla, compatibilidad con mandos, modo de ahorro de energía, sincronización de partidas guardadas, seis idiomas (inglés, chino, español, ruso, coreano y portugués), y todo un conjunto de modos de fin de juego y mejoras de calidad de vida que el original nunca tuvo.

**No es:**

- Un emulador, juego en la nube ni streaming.
- **Una fuente de contenido del juego. No contiene ninguno ni distribuye ninguno.** En este repositorio no hay programa del juego, arte, textos, tablas de datos ni shaders; todo eso se genera en tu propia máquina a partir de tus propios archivos (consulta [docs/GAME_FILES.md](docs/GAME_FILES.md) (en inglés)). Lo que sí incluye el repositorio es la información de interfaz que registramos para que el port funcione —descripciones de interfaz de los shaders, la tabla de funciones de la API gráfica, direcciones dentro del programa y similares—, detallada elemento por elemento en [docs/DERIVED.md](docs/DERIVED.md) (en inglés).
- En línea. No hay multijugador; el juego funciona totalmente sin conexión y no necesita ninguna cuenta en línea.

## Probado a fondo

La versión Android se ha probado en una variedad de dispositivos Android ARM64 con Snapdragon y otros procesadores, garantizando un rendimiento sólido desde chipsets de rango medio hasta los más potentes.

| | Modelos |
|---|---|
| Dispositivos Android | Teléfonos con ARM64, Snapdragon 8+ Gen 1 y posteriores, Snapdragon 7+ Gen 2, Dimensity 9200+, Exynos 2400 y otros procesadores ARM64 |
| Requisitos | Android 12 o posterior, Vulkan 1.1 |
| Rango de rendimiento | Desde 30-60 fps en dispositivos de rango medio hasta 60 fps consistentes en dispositivos de gama alta |

Todos los dispositivos probados completaron con éxito Normal, Pesadilla e Infierno con varios personajes.

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/act1.jpg" width="19%" alt="Acto I">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/act2.jpg" width="19%" alt="Acto II">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/act3.jpg" width="19%" alt="Acto III">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/act4.jpg" width="19%" alt="Acto IV">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/act5.jpg" width="19%" alt="Acto V">
</p>

## Rápido, fluido y amable con la batería

Medido en un dispositivo real (teléfono Android con Snapdragon 8+ Gen 1):

| Elemento | Lectura |
|---|---|
| Tasa de fotogramas en partida | **60 fps**, estables, sin caídas una vez que el dispositivo se calienta |
| Apertura de la app | 0,15 s |
| Hasta el menú principal | aprox. 1 s |
| Del menú principal a una partida | **aprox. 1 s** |
| Quick Restart (reinicio rápido), de vuelta en partida | aprox. 1,2 s |
| Fotograma más largo al cambiar de acto | aprox. 0,1 s |
| Consumo de todo el dispositivo, 60 fps | **aprox. 4 W** (en el campamento, brillo al 50%): casi 5 horas de juego continuo con una carga completa |
| Consumo de todo el dispositivo, modo de ahorro de energía a 30 fps | **aprox. 2 W**, cerca de la mitad que a 60 fps, para aproximadamente el doble de autonomía |

<sub>Condiciones de medición: el consumo es el de todo el dispositivo, medido en un teléfono Android con Snapdragon 8+ Gen 1, de pie en el campamento del Acto I con el brillo al 50%; los 60 fps y el modo de ahorro de energía se midieron en la misma escena. La autonomía se calcula a partir del consumo medido y la capacidad de la batería, no jugando de carga completa a vacía.</sub>

El paquete de instalación ocupa apenas algo más de 100 MB. Los recursos del juego (unos 5,6 GB) se colocan en el teléfono por separado, y actualizar la app no toca ni tus partidas guardadas ni los recursos.

Por qué es tan rápido: el programa se ejecuta de forma nativa y ni una sola instrucción pasa por emulación; los gráficos van directamente a Vulkan; todos los shaders se traducen sin conexión y se compilan de antemano, así que no se compila nada al entrar en una escena nueva.

## Rediseñado para los dedos

Esto no es un mando pegado sobre la pantalla. Cada panel y cada acción se rehicieron para los dedos con un único principio de diseño: **conservar el lenguaje de interfaz original y usar gestos en lugar de añadir botones a la pantalla**. El tamaño del texto y de las zonas táctiles está pensado para los dedos. Sabes jugar en cuanto lo tomas en tus manos, y sigue siendo cómodo en sesiones largas.

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/touch_game.jpg" width="49%" alt="La interfaz táctil: joystick y botones de habilidad">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_belt.jpg" width="49%" alt="En el campamento: cinturón con pociones, retrato del mercenario y minimapa">
</p>

- **Moverse**: un joystick virtual con diagonales precisas; toca a un PNJ o el suelo para ir hasta allí automáticamente; las puertas, los portales y las entradas de cuevas se pueden tocar en toda su superficie.
- **Combatir**: pulsa un botón de habilidad para lanzarla, mantenlo pulsado para seguir lanzándola, **arrastra para apuntar en cualquier ángulo**; los monstruos cercanos se seleccionan automáticamente. Dos juegos de habilidades. Las habilidades de tus armas secundarias se lanzan con un solo toque —el juego cambia de arma, lanza la habilidad y vuelve a cambiar— y el botón muestra las cargas restantes.
- **Barra de vida del jefe**: fija en la parte superior de la pantalla, con el porcentaje restante.
- **Objetos**: tocar, tocar dos veces, mantener pulsado y arrastrar y soltar siguen a tu dedo. Toca dos veces una pieza de equipo para equiparla o quitártela; arrastra un objeto a cualquier parte del panel del vendedor para venderlo; en una pila, tocar dos veces toma 1 y mantener pulsado toma 3; mantén pulsada una casilla vacía del inventario para ordenarlo todo.
- **Texto**: se escribe con el teclado del sistema. Los nombres de personaje pueden estar en chino; deja el nombre en blanco para obtener uno aleatorio.
- **Pantalla**: la pantalla se llena de borde a borde en la mayoría de dispositivos Android, adaptándose a diversos tamaños y relaciones de aspecto; la interfaz se centra sola al abrir un panel; la imagen 3D se puede aclarar.

### Mando

Conecta un mando y pulsa cualquier botón: la interfaz cambia a la distribución original para mando, con indicaciones de botones en la parte inferior de cada panel. Toca la pantalla y vuelves al instante a la interfaz táctil. El inventario, el alijo (Stash), el árbol de habilidades, la Chronicle y los ajustes se pueden manejar por completo con el mando, con la misma asignación de botones que en Switch. Con un mando de Xbox, la asignación cambia sola a la de la versión de PC / Xbox (abajo confirma, derecha vuelve atrás) y las indicaciones muestran los iconos de botones de Xbox; no hay que activar nada. Con un mando de PlayStation (DualSense o DualShock 4), las indicaciones cambian a los iconos de PlayStation del propio juego (✕ confirma, ○ vuelve atrás); lo aportó [@Ti800](https://github.com/Ti800) ([#119](https://github.com/jhaizhou-ops/d2r-mobile/pull/119)).

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_pad_combat.jpg" width="49%" alt="Combate con un mando conectado">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_pad_inventory.jpg" width="49%" alt="Navegando por el alijo con un mando, con indicaciones de botones en la parte inferior">
</p>

## Nuevas formas de jugar, sobre la base del original

Terminar el juego original es solo el principio. Sin tocar las reglas originales, añadimos todo un conjunto de contenido de fin de juego que te mantiene farmeando.

### Greater Rift

Se entra por el portal rojo de Harrogath tras completar Infierno. Hay 100 niveles y los monstruos se hacen más fuertes en cada uno; llena la barra de progreso y derrota al Rift Guardian en menos de 15 minutos para superar un nivel. Cada 2 niveles superados otorgan +1 punto de habilidad y +5 puntos de atributo, y el límite de nivel de las habilidades sube de 20 a 40. Cada 10 niveles hay una recompensa por la primera vez que lo superas, y superar el nivel 10 desbloquea seis nuevas ranuras de equipo para tu mercenario.

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_panel.jpg" width="40%" alt="El panel de selección de nivel de la Greater Rift">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/rift_game.jpg" width="58%" alt="Combate dentro de una Greater Rift">
</p>

### Endgame Boss Rush, modo Elysium y el Kill Board

- **Endgame Boss Rush** (desafío de jefes de fin de juego): se desbloquea tras completar Infierno y tiene 12 fases; la fase 11 es Diablo Clone y la fase 12 son los tres jefes Uber.
- **Modo Elysium** (se elige al crear el personaje): objetos únicos ×5, objetos de conjunto ×3, runas ×5; la probabilidad de «no soltar nada» se reduce a una décima parte, y los jefes siempre sueltan botín como en la primera vez que los matas.
- **Kill Board** (tablero de muertes): para cada jefe, el número de muertes, la hora de la primera muerte, cuántos objetos únicos y de conjunto ha soltado, y tus tiempos de muerte mejor y promedio.

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/es_killboard.jpg" width="49%" alt="El Kill Board">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/es_mode_select.jpg" width="49%" alt="Elección del modo Elysium al crear el personaje">
</p>

### Almacenamiento: el paraíso del coleccionista

- **Alijo Chronicle**: cada objeto único y de conjunto identificado tiene su propia casilla fija, compartida por todos los personajes, con búsqueda y con depósito y retirada; el botón Deposit envía allí con un solo toque los objetos únicos y de conjunto de tu inventario y del Cubo horádrico.
- **Alijo (Stash)**: ampliado a 14 columnas, con 5 páginas personales y 5 páginas compartidas.
- **Trove**: las páginas de gemas, runas y materiales fusionadas en una sola, con la cuadrícula de creación del Cubo horádrico en el centro, para que encontrar cosas y crear objetos ya no implique ir saltando entre páginas. Las runas, gemas y materiales que pongas en las páginas personales o compartidas se archivan aquí automáticamente.
- **Pouch**: un inventario ampliado. Las runas y gemas que encuentres por el mundo van a él automáticamente y no ocupan espacio en el inventario.

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_trove.jpg" width="49%" alt="El Trove: gemas, runas, materiales y la cuadrícula de creación en una sola página">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/es_chronicle.jpg" width="49%" alt="El alijo Chronicle">
</p>

### Farmeo sin esfuerzo

| | |
|---|---|
| Relanzamiento automático de mejoras | Las habilidades de mejora (buffs) que has aprendido no necesitan una ranura en la barra de habilidades: cuando una mejora se agota, se vuelve a lanzar en cuanto te quedas quieto; las mejoras que vienen de tus armas secundarias (como Battle Orders de Call to Arms) cambian de arma, se relanzan y vuelven a cambiar solas |
| Pociones y cinturón | El consumo automático tiene dos niveles: una poción de curación por debajo del 50% de vida y una poción de rejuvenecimiento por debajo del 30%; **tu mercenario recibe pociones automáticamente con la misma regla**. Las pociones del suelo se recogen automáticamente cuando hay espacio en el cinturón; toca dos veces una casilla vacía del cinturón para rellenarlo entero |
| Filtro de botín | A partir de Pesadilla, el filtro de botín original se activa automáticamente para ocultar lo que estorba: filtrado ligero en Pesadilla, intenso en Infierno |
| Recogida automática | Las runas y gemas de bajo nivel van directamente al Pouch; las de alto nivel se dejan para que las recojas tú |
| Avisos de botín valioso | Las runas de alto nivel y los objetos únicos levantan un haz de luz y caen con un sonido distinto; el teléfono vibra con una de tres intensidades —suave, media o fuerte— según su valor |
| Asistente de palabras rúnicas | Mantén pulsada una base con engarces para ver las palabras rúnicas que puede formar y sus atributos; cuando tengas las runas, engárzalas todas con un solo toque |
| Guía en el minimapa | Cada mapa marca su Waypoint y sus salidas, con el nombre del Waypoint y de la zona a la que lleva cada entrada; cada objetivo de misión aparece en el mapa; cuando un objetivo está fuera de la pantalla, su nombre se escribe a lo largo del borde |
| Tareas tediosas eliminadas | Identificación gratuita, Town Portal gratuito sin necesidad de pergaminos, aparición justo al lado del Waypoint, Quick Restart, mercancía de los vendedores renovable, redistribución gratuita e ilimitada con Akara |
| Partidas guardadas | Se guardan de inmediato al cambiar de app, al cerrarla deslizando o al salir |
| Modo de entretenimiento (experimental) | Cámara sobre el hombro y en primera persona: arrastra la mitad derecha para mirar alrededor, flechas para los monstruos fuera de la imagen y un indicador de orientación en el mapa ([detalles](docs/over-the-shoulder-camera.md); con [@yyan160](https://github.com/yyan160), [#165](https://github.com/jhaizhou-ops/d2r-mobile/pull/165)) |

La mayoría de las funciones se pueden activar o desactivar una por una en el juego, en Options → Custom.

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/es_runeword.jpg" width="32%" alt="El asistente de palabras rúnicas">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/es_map_goal.jpg" width="33%" alt="El objetivo de misión indicado bajo el nombre de la zona, junto al minimapa">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/en_map.jpg" width="33%" alt="El mapa a pantalla completa">
</p>

### Español, inglés, chino, ruso, coreano y portugués

Todo el juego cambia entre español, inglés, chino, ruso, coreano y portugués en Opciones → Extras (seis opciones en dos filas de tres); tras reiniciar, la interfaz queda en el idioma que elegiste. La primera vez que lo abres sigue el idioma de tu dispositivo (el español de España usa los textos esES del juego y el de otras regiones, los textos latinoamericanos esMX; el ruso usa los textos ruRU y el portugués los ptBR). En español, ruso, coreano y portugués, los objetos, las habilidades y los monstruos usan la terminología oficial del juego, y todo lo que añadimos —Grieta superior, Crónica, la página de ajustes, las indicaciones de gestos y los rótulos del mapa— también está traducido (las notas de objetos solo existen en chino y español). El ruso es el texto ruRU del juego, el coreano su texto koKR y el portugués su texto ptBR (de Brasil), sin variantes regionales. Voces: en español quedan en inglés; en ruso, en coreano y en portugués se usan las voces originales si tus archivos del juego las incluyen (un paquete hecho con los datos completos del juego las trae) y, si no, en inglés; en chino, voces en chino. El coreano lo aportó [@soulsakura](https://github.com/soulsakura) ([#118](https://github.com/jhaizhou-ops/d2r-mobile/pull/118)).

<p align="center">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/es_game.jpg" width="58%" alt="Partida con la interfaz en español">
  <img src="https://github.com/jhaizhou-ops/d2r-mobile/releases/download/assets/rift_panel_zh.jpg" width="40%" alt="El mismo panel de la Greater Rift en chino">
</p>

## Cómo funciona

```mermaid
flowchart LR
    G["Your game files<br/>(program + resources)"] --> P["Rewriter<br/>changes only a few instructions"]
    G --> S["Shader translation<br/>original → Vulkan GLSL"]
    P --> H["Host<br/>system services"]
    S --> X["Graphics layer<br/>Vulkan"]
    H --> A["Android app<br/>touch and interface"]
    X --> A
```

| Parte | Dónde | Qué hace |
|---|---|---|
| Reescritor del programa | `dm/tools/patch_nso.py` | Reescribe solo las pocas instrucciones que no pueden ejecutarse sin cambios bajo el kernel de Linux de Android y deja el resto del programa byte a byte como se publicó |
| Anfitrión (host) | `dm/host` | Carga el programa reescrito y proporciona los servicios de plataforma a los que llama |
| Gráficos | `dm/gfx` | Implementa la API gráfica del juego sobre Vulkan; los shaders se traducen sin conexión a partir de los originales del juego |
| App de Android | `dm/android` | El contenedor de Android, la capa táctil y la presentación con Vulkan |
| Gráficos con Vulkan | `dm/gfx/vulkan` | La API gráfica sobre Vulkan para Android |
| Verificación | `dm/verify` | Comprueba que el código reescrito se comporta exactamente igual que el original, además de las barreras de regresión por las que pasa cada cambio |

**Por qué puedes confiar en él:** la estabilidad no es cuestión de suerte. Las herramientas de pruebas y verificación forman parte del proyecto: pruebas unitarias para el anfitrión y la capa gráfica, una comprobación de equivalencia para cada instrucción reescrita, regresión con recorridos automatizados por script para la interfaz táctil y pruebas de humo en dispositivos reales. Empieza por `make -C dm/host/tests run`, `make -C dm/gfx/tests run` y `dm/verify/regress.sh`.

## Android

Los teléfonos Android usan procesadores ARM64, igual que la Switch, así que el propio programa del juego se ejecuta directamente en el teléfono, sin emular la CPU. Esta versión lleva a Android todo el anfitrión —llamadas al sistema, sistema de archivos, audio, entrada, partidas guardadas— y sustituye la capa gráfica por Vulkan.

Medido en teléfonos Android ARM64 reales (ajustes por defecto del producto: escala de renderizado 3D limitada a 0.85 y reducida dinámicamente cuando se pierden fotogramas):

| Teléfono | Resultado |
|---|---|
| Redmi K50 Ultra (Snapdragon 8+ Gen 1, Adreno 730, Android 15) | Campamento, combate en la Guarida del Mal, combate en el Nivel de las Vacas: **mediana de 60 fps**, GPU unos 14–15 ms por fotograma |
| OnePlus 13 (Adreno 830) | Jugable; cuando aparece cierto efecto de luz en el campamento, a veces parpadean durante un instante pequeños cuadros negros (en investigación) |

Requisitos mínimos: ARM64, Android 12 (API 31) o posterior y una GPU con Vulkan 1.1.

**Cómo usarlo hoy**: instala el APK (no contiene ningún contenido del juego; compílalo desde el código fuente, ver [dm/android/README.md](dm/android/README.md)), ábrelo, selecciona tu propia copia de `prod.keys` y la carpeta con tus archivos `.nsp` base y de actualización, y toca **Prepare the game**. La app extrae y convierte el juego en el teléfono (aproximadamente 15–20 minutos, con una notificación de progreso y un botón Cancelar) e inicia el juego; después puedes borrar las claves y paquetes del teléfono. Sin ordenador, sin adb. Los pasos completos están en [docs/ANDROID.md](docs/ANDROID.md).

## Qué dispositivos son compatibles

**Requisitos:** teléfono Android con procesador ARM64, Android 12 (API 31) o posterior, y una GPU compatible con Vulkan 1.1.

| Dispositivo | ¿Se puede jugar? | Requisitos adicionales | Notas |
|---|---|---|---|
| **Teléfono Android (ARM64, Android 12+, Vulkan 1.1)** | Sí | Instala el APK y configura el juego en el teléfono usando tus propios archivos `prod.keys` y `.nsp`, ver [docs/ANDROID.md](docs/ANDROID.md) | Medido por los autores del port: Redmi K50 Ultra mediana de 60 fps; OnePlus 13 jugable, con ocasionales pequeños cuadros negros parpadeando un instante; probado en un vivo X200 Ultra |
| **Teléfono Android, ARM64, Android 11 o anterior** | No compatible | — | Se requiere Android 12 o posterior |
| **Teléfono Android con procesador de 32 bits** | No compatible | — | Solo se soportan procesadores ARM64 |

## Primeros pasos

Juegues en un teléfono Android, empiezas con **los archivos del juego que compraste**: la edición de Switch de Diablo II: Resurrected más la expansión Reign of the Warlock, actualizada a la 1.0.34.0 o la 1.0.35.0 (la versión que muestra la consola; corresponden a las versiones de PC 3.3.94012 y 3.4.95035, y los nombres de directorio y las herramientas de este repositorio usan 3.3.94012 como nombre fijo para ambas). Este proyecto está hecho para la versión con esa expansión; usarlo sin la expansión no está soportado ni se ha verificado. Cómo prepararlos se explica en [docs/GAME_FILES.md](docs/GAME_FILES.md) (en inglés).

> Este proyecto proporciona únicamente herramientas y un contenedor de instalación que no contiene ningún contenido del juego. No distribuimos ni respaldamos, y no nos hacemos responsables de, ningún tercero que distribuya recursos del juego, ejecutables del juego o paquetes de instalación que contengan contenido del juego. Usa únicamente archivos del juego que poseas legalmente.

Este proyecto está implementado sobre la edición de Switch 1.0.34.0 (que corresponde a la versión de PC 3.3.94012) y también admite la 1.0.35.0 (PC 3.4.95035): las herramientas reconocen la versión por el build ID del programa principal y trasladan cada dirección fija al mismo punto de la 1.0.35.0 (`dm/tools/port_map.py`). Las demás versiones se rechazan. Usuarios de la comunidad han informado de que adaptaron otras versiones por su cuenta siguiendo la estructura de este repositorio y que las ejecutaron con éxito. Las tablas de reglas están agrupadas por versión del juego (en `dm/tools/patch_nso.py`, indexadas por el build ID del programa principal); te invitamos a contribuir con la versión que hayas adaptado.

### Android: instala la app y configura tu juego

Sin herramientas de compilación, sin Mac, sin ordenador ni adb necesarios para jugar. Los pasos completos y qué hacer cuando algo va mal están en [docs/ANDROID.md](docs/ANDROID.md).

1. Pon tus propios archivos `prod.keys` y los archivos `.nsp` base y de actualización del juego en el teléfono (en cualquier carpeta; ver [docs/GAME_FILES.md](docs/GAME_FILES.md)). Debe haber unos 2× el tamaño del paquete más 9 GB libres mientras se prepara el juego; aproximadamente 6,3 GB permanecen después.
2. Instala el APK y ábrelo. Toca **Select prod.keys** y **Select game folder**, luego **Prepare the game**.
3. Mantén el teléfono cargado y espera (aproximadamente 15–20 minutos). Una notificación muestra el progreso y tiene un botón Cancelar; una ejecución cancelada o interrumpida no deja nada atrás.
4. ¡Juega! Los siguientes inicios van directamente al juego, y puedes borrar las claves y paquetes del teléfono.

Para una versión nueva instala el nuevo APK sobre el anterior; tus partidas guardadas se conservan. Para compilar el APK tú mismo desde el código fuente, ver [dm/android/README.md](dm/android/README.md). Los desarrolladores aún pueden hacer un paquete de importación en un ordenador (ver [docs/ANDROID.md](docs/ANDROID.md)).

## Limitaciones conocidas

| Elemento | Estado |
|---|---|
| Juego en línea | Fuera del alcance del proyecto; totalmente sin conexión |
| Versión para Android | Algunos detalles táctiles aún se están puliendo; consulta la sección «Android» más arriba |
| Paquetes del juego `.nsp` / `.xci` | Las herramientas solo comprueban la versión del programa principal y no distinguen formatos de paquete |
| Crear el paquete en Linux | Probado en Windows y Mac |

## Contribuciones y comentarios

- Si encuentras un problema, abre un issue (hay una plantilla); adjuntar el archivo que exporta Share Diagnostics en el menú de pausa es lo que más ayuda.
- Para cambiar el código: primero consigue que pasen los puntos de entrada de pruebas. Cada cambio tiene que superar las barreras de regresión.

**Llevarlo a otros juegos:** alguien ya ha probado otros juegos de Switch sobre el mismo anfitrión. El anfitrión tiene algunos comportamientos que están activados por defecto en Android y se escribieron para este juego en concreto; otro juego tropieza con ellos primero, así que desactívalos o sácalos antes de empezar:

- `dm/host/hle_oe.c`: la escala de renderizado 3D vale 0.75 por defecto en los teléfonos (la app de Android la fija en 0.85), y `scale3d_tick` la reescribe en desplazamientos dentro del renderizador de este juego; con otro juego, eso es un puntero descontrolado.
- `dm/host/hle_fs.c`: la siembra del alijo compartido en el primer arranque (`DM_STASH_SEED`) y los ajustes predeterminados de la distribución táctil (`DM_TOUCH_DEFAULTS`) están activados por defecto en Android.
- `dm/host/main.c`: el limitador de vaciado de partidas guardadas parchea una constante en una dirección fija del programa del juego; `argv[0]` está fijado en el código como `"D2R"`.
- `dm/host/hle_time.c`: el interruptor de prueba de hora fija reconoce una dirección fija del programa del juego.
- `dm/host/dm_cloudsync.c`: los directorios de personajes se reconocen por `.d2s`.
- `dm/host/dm_cursor.c` y `dm/host/dm_world.c`: los archivos completos son específicos de este juego.

Lo más limpio sería mover estos valores predeterminados a una configuración por juego y mantener el anfitrión libre de valores predeterminados específicos de un juego; los pull requests en esa dirección son bienvenidos.

## Documentación por partes

| Documento | Contenido |
|---|---|
| [dm/README.md](dm/README.md) (en inglés) | Cómo funciona el conjunto, estructura de directorios, comandos habituales, los archivos fuente del anfitrión |
| `dm/gfx/vulkan/INTEGRATION.md` | La capa gráfica de Vulkan y la cadena de traducción de shaders para Android |
| [dm/android/README.md](dm/android/README.md) (en inglés) | Android: estructura del código, compilación, los archivos que hay que poner en el teléfono y la lista de comprobación |
| [dm/verify/README.md](dm/verify/README.md) (en inglés) | Qué comprueba cada herramienta de verificación y qué necesita |
| [docs/GAME_FILES.md](docs/GAME_FILES.md) (en inglés) | Archivos del juego: cuáles necesitas, cómo obtenerlos de tu propia consola, dónde ponerlos |
| [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md) (en inglés) | Dependencias y licencias de terceros |
| [docs/DERIVED.md](docs/DERIVED.md) (en inglés) | Material relacionado con el juego en este repositorio: qué hay, qué no hay y por qué |
| [docs/ANDROID.md](docs/ANDROID.md) (en inglés) | Jugar en un teléfono Android: instalar el APK, preparar el juego en el teléfono, versiones nuevas, problemas |
| [docs/qa-rift-pet-life.md](docs/qa-rift-pet-life.md) (en inglés) | Lista de comprobación de regresión para la vida de los esbirros en las Greater Rifts (qué se ha ejecutado y qué no; se agradecen aportaciones) |
| [docs/ANDROID_COLLABORATION.md](docs/ANDROID_COLLABORATION.md) (en inglés) | Colaboración en el desarrollo de Android: quién trabaja dónde, cómo participar, estado medido y trabajo pendiente; las notas de cada ronda están en [docs/android-notes/](docs/android-notes/) |

## Aviso legal

**Debes poseer el juego, incluida la expansión Reign of the Warlock.** Este es un proyecto independiente y sin fines comerciales. No está afiliado a Blizzard Entertainment ni a Nintendo, ni cuenta con su respaldo o patrocinio. Diablo y Blizzard Entertainment son marcas comerciales de Blizzard Entertainment, Inc.; Nintendo Switch es una marca comercial de Nintendo. Úsalo solo con una copia del juego que poseas.

## Agradecimientos

**La versión para Android viene de la comunidad. Gracias especiales a:**

- **[@yyan160](https://github.com/yyan160)** (Yuechuan Yang): el port a Android ([#113](https://github.com/jhaizhou-ops/d2r-mobile/pull/113)): la app de Android, el anfitrión JNI, la capa táctil, la presentación con Vulkan, una ronda completa de optimización medida paso a paso en un teléfono (el campamento en el Redmi K50 Ultra pasó de 7.7 fps a una mediana de 60 fps) y los cambios que permiten que el anfitrión común se compile y ejecute en Android.

Este proyecto se apoya en el trabajo de código abierto que aparece a continuación. Gracias a sus autores y mantenedores.

- **Ryujinx** (Ryubing 1.3.2, MIT): `dm/third_party/ryujinx` incluye sin cambios su traductor de shaders (los proyectos Ryujinx.Graphics.Shader, Spv.Generator y Ryujinx.Common), que traduce los shaders del juego de Switch a SPIR-V.
- **deko3d** (devkitPro, zlib): el algoritmo de tamaño de disposición de texturas de `dm/gfx/nvn/nvn_tex.c` está portado de él.
- **nvn.h** (h1k421, MIT): las declaraciones de la API gráfica en `dm/gfx/nvn/include/nvn.h`.
- **libdeflate** (Eric Biggers, MIT): descompresión de los datos del juego.
- **bcdec** (iOrange, MIT o Unlicense): decodificación de texturas BC en dispositivos que no admiten los formatos BC.
- **FLIP** (NVIDIA, BSD 3-Clause): la métrica de diferencia de imagen usada en las comprobaciones de calidad de imagen.
- **Parche de corrección sin conexión** (LFS Mod Offline Fix): las reescrituras de `dm/tools/patch_nso.py` que permiten que el juego funcione sin conexión provienen de este parche de la comunidad.
- Herramientas usadas para compilar y verificar: SPIRV-Cross (de SPIR-V a Vulkan GLSL), .NET, Capstone y Unicorn (desensamblado y comprobaciones de equivalencia de las reescrituras), Pillow, numpy, lz4, hactool (extracción de archivos de un paquete del juego) y LLVM. Las versiones y los enlaces están en [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md) (en inglés).

## Licencia

MIT, consulta [LICENSE](LICENSE). El código de terceros conserva su propia licencia en su propio directorio; consulta [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md) (en inglés).
