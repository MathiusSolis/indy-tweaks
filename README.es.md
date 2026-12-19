# indy-tweaks

> **Hecho con IA.** Todo lo técnico de este repositorio lo hizo Claude, el asistente de IA de Anthropic: la
> ingeniería inversa, el código y la documentación. Trabajamos juntos sobre el juego en vivo: yo probé cada paso y
> decidí cómo tenía que quedar, y el resultado es el que buscaba. No revisé el código en detalle; soy programador,
> pero no especialista en bajo nivel/x86 ni en modding de juegos. Por eso dejé aquí todo lo necesario para comprobar,
> recompilar o mejorar el trabajo, por si alguien con esa experiencia quiere revisarlo o llevarlo más lejos. Ver
> [docs/RESEARCH.md](docs/RESEARCH.md) (en inglés).

[English](README.md) · **Español**

**indy-tweaks** es un mod para **LEGO Indiana Jones: The Original Adventures** (PC, versión de Steam,
`LEGOIndy.exe`). Quita los **tirones al pasar de una parte de un nivel a otra** y corrige dos **problemas de física a
más de 60 FPS**: personajes que suben los escalones muy lento y saltos que fallan en algunas plataformas.

Más adelante se sumarán otras mejoras, como la corrección para pantallas panorámicas.

## Qué corrige

### Tirones (stuttering)

> [!NOTE]
> **Los tirones no tienen que ver con la tasa de FPS en sí**, sino con cómo trabaja el juego por dentro: repite un
> trabajo pesado cada vez que carga una parte del nivel, y el dibujo tiene que esperar. Eso es lo que corrige el mod.
> Ocurren a cualquier tasa.
>
> Probado a 60 y 120 FPS.

#### Tirones al cambiar de zona

Cada nivel está dividido en partes. Mientras juegas, el juego carga en segundo plano la parte hacia la que te
acercas, para que al entrar no haya pantalla de carga. En ciertos puntos de un nivel, cada vez que los cruzas, el
juego se congela un instante (unos 50-70 ms, varios fotogramas seguidos). Si vas y vuelves, el tirón se repite en
cada cruce, en cualquier PC.

La causa no es la carga en sí, sino una sola textura: un **cube map** de 1 MB (la textura de seis caras que se usa
para los reflejos del entorno). En cada carga, el juego lo vuelve a procesar desde cero con D3DX, la biblioteca
gráfica de Microsoft, lo que tarda unos 60-70 ms. Y lo hace **con el candado de dibujo del motor tomado**: el hilo
principal necesita ese candado para dibujar el fotograma siguiente, así que espera a que termine. De ahí el
congelón.

indy-tweaks se queda con ese cube map la primera vez que se crea y, cuando el juego pide exactamente los mismos
datos, le entrega el que ya está hecho. Solo el primer cruce de cada sesión conserva el tirón; los siguientes van
fluidos. Solo se guardan los cube maps que tardaron 10 ms o más en crearse (como mucho 32), así que el gasto de
memoria es mínimo.

**Probado** en una zona que daba un tirón en cada cruce, ida y vuelta, y en una cueva de esa misma zona que
también lo daba: después del primer cruce, ningún tirón.

#### Caché de shaders

El juego también compila sus shaders (los pequeños programas que le dicen a la tarjeta gráfica cómo dibujar cada
material) mientras se juega. indy-tweaks guarda los ya compilados en la carpeta `IndyTweaks-cache`, junto al juego,
para que las cargas siguientes se salten la compilación. En LEGO Star Wars: The Complete Saga esa compilación era una
de las causas de los tirones; en este juego no bloquea el dibujo, así que aquí solo ahorra algo de tiempo de carga.

### Física a más de 60 FPS

El juego fue pensado para 60 FPS, y [PCGamingWiki](https://www.pcgamingwiki.com/wiki/Lego_Indiana_Jones:_The_Original_Adventures#Game_breaking_bugs_at_high_frame_rates)
describe dos problemas por encima de esa tasa. El mod corrige los dos: a cualquier tasa de FPS, el personaje sube y
salta como a 60. A 60 FPS no cambia nada.

#### Subir escalones muy lento

Mientras más FPS, más lento sube el personaje las escaleras y otros bordes pequeños. Cada vez que toca el borde de un
escalón, el juego le quita parte de la velocidad, y lo hace **en cada fotograma**: a 120 FPS la pierde el doble de
veces por segundo que a 60. El mod hace que pierda lo mismo por segundo que a 60 FPS.

Tiempo en subir el mismo tramo de una escalera:

| | Tiempo |
|---|---|
| 60 FPS, original | 1,85 s |
| 120 FPS, sin el arreglo | 2,45 s |
| 120 FPS, con el arreglo | 1,86 s |

#### Saltos que fallan en algunas plataformas

A FPS muy altos, el personaje no puede saltar cuando está parado sobre ciertos objetos, como mesas o piezas de LEGO:
aprietas saltar y se queda en el mismo lugar. En su primer fotograma, el salto sube tan poco que el juego cree que el
personaje sigue parado ahí, y lo cancela. El mod hace más grande ese primer paso.

A 500-1000 FPS, saltando desde el suelo y sobre esos objetos, sin el arreglo fallaron 34 de 44 saltos; con el
arreglo, ninguno de 18. También corrige una pequeña pérdida de altura: a 120 FPS los saltos llegaban un 2 % más bajo
que a 60.

**Hasta dónde se probó:** el mismo nivel a 60 y a 120 FPS, sin notar diferencias, y los saltos también a 500-1000 FPS.
El juego no se ha completado de principio a fin con el mod. Con estos arreglos no debería haber problemas, pero si
encuentras alguno, [avísalo](#errores-y-colaboración).

### Opcional: subir más rápido

Incluso a 60 FPS el personaje se frena bastante en las escaleras. Si quieres que suba más rápido, aumenta
`ClimbSpeed` en `IndyTweaks.ini`. Solo afecta a los jugadores. Ver [Configuración](#configuración).

El valor no tiene límite, para que cada uno busque la velocidad que más le guste. Se probó hasta cerca de `1.9`: con
valores más altos el personaje podría comportarse raro al subir. Si te pasa, bájalo.

## Configuración

`IndyTweaks.ini`, junto al `.asi`. Puedes cambiarlo mientras juegas: guarda el archivo y se aplica en uno o dos
segundos.

```ini
[Physics]
FixAbove60fps = on
ClimbSpeed = 1.0
```

| Opción | Qué hace |
|---|---|
| `FixAbove60fps` | `on` (por defecto): subir y saltar como a 60 FPS, a cualquier tasa. `off`: como el juego original. |
| `ClimbSpeed` | `1.0` (por defecto): la velocidad original. Cualquier valor más alto es más rápido, por ejemplo `1.5`. Desde cerca de `2.2` los escalones ya no frenan al personaje y un valor mayor no cambia nada. |

## Jugar a más de 60 FPS en Linux

En pantalla completa el juego pide un modo de 60 Hz, y DXVK lo limita a 60 FPS aunque la pantalla funcione a más. Para
quitar ese límite, agrega esto a las opciones de lanzamiento y deja activada la sincronización vertical del juego, para
que siga a tu pantalla:
```
DXVK_CONFIG="d3d9.maxFrameRate = -1" WINEDLLOVERRIDES="dinput8=n,b" %command%
```
Probado a 120 FPS en una pantalla de 120 Hz. En Windows todavía no se ha probado.

## Próximamente

- Corrección para pantallas panorámicas (de 16:9 a 32:9).
- Otras mejoras que vayan apareciendo al jugarlo.
- Un ajuste del **campo de visión (FOV)** de la cámara. En pantallas muy panorámicas el juego puede sentirse como
  con zoom; el ajuste de FOV aleja un poco la cámara para que veas más a tu alrededor.

## Versiones de las tiendas

El objetivo es que funcione con las versiones de **Steam** y de **GOG**. Por ahora solo está probado con la de Steam.
La de GOG suele traer el mismo juego sin la protección de Steam, pero su ejecutable no tiene por qué ser idéntico, así
que está pendiente de comprobar. Si el mod no reconoce el ejecutable, no toca nada y lo indica en el registro.

Para cualquier otra versión, el código está abierto: las direcciones y cómo se encontró cada una están en
[docs/RESEARCH.md](docs/RESEARCH.md) (en inglés), así que se puede adaptar, a mano o con ayuda de una IA.

**Pendiente:** que el mod busque el código que corrige por su forma (su "huella" de bytes) en vez de usar posiciones
fijas del ejecutable, para que funcione con otras compilaciones del juego, como la de GOG, sin tener que adaptarlo.
Ya está hecho en [indy-adventures-tweaks](https://github.com/MathiusSolis/indy-adventures-tweaks).

## Instalación

Por ahora no hay releases para descargar: hay que compilarlo (ver
[Compilar desde el código fuente](#compilar-desde-el-código-fuente)). Más adelante se publicarán releases listas para
usar.

Requisitos:
- La versión de **Steam** de LEGO Indiana Jones: The Original Adventures. Las otras versiones se detectan y no se
  tocan (ver el registro).
- Un cargador de ASI: [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), compilación Win32,
  renombrado a **`dinput8.dll`** (el juego carga DirectInput 8).

Pasos:
1. Copia `dinput8.dll`, `IndyTweaks.asi` e `IndyTweaks.ini` a la carpeta del juego, junto a `LEGOIndy.exe`.
2. **Linux / Steam Deck (Proton):** Wine solo usa un `dinput8.dll` nativo si se lo indicas. Agrega esto a las
   opciones de lanzamiento del juego en Steam:
   ```
   WINEDLLOVERRIDES="dinput8=n,b" %command%
   ```
3. Inicia el juego. `IndyTweaks.log` aparece junto al `.asi`, por ejemplo:
   ```
   IndyTweaks 0.2
   Shader compilation without the render lock + cache: on
   Cube map reuse: on
   Steps and jumps: on (FixAbove60fps on, ClimbSpeed 1.00)
   cube map e6f218d195b14928 (1048784 bytes) built in 71.6 ms: kept for reuse
   ```

Para desinstalar, borra `IndyTweaks.asi` e `IndyTweaks.ini` (y, si quieres, la carpeta `IndyTweaks-cache`; se vuelve a crear sola).

## Compilar desde el código fuente

En Arch / CachyOS:

```sh
sudo pacman -S mingw-w64-gcc
make          # genera IndyTweaks.asi
```

En otros sistemas sirve cualquier toolchain MinGW-w64 i686 (`i686-w64-mingw32-gcc`).

## Cómo funciona (versión corta)

- Los archivos `.asi` son DLL normales de Windows con otra extensión. El juego carga el cargador de ASI
  (`dinput8.dll`) como si fuera DirectInput, y este carga todos los `.asi` de la carpeta.
- El ejecutable de Steam está protegido por SteamStub, que descifra el código al arrancar. indy-tweaks espera a que
  aparezcan los bytes esperados del código del juego y a que las importaciones de D3DX estén resueltas; con otra
  versión del juego no cambia nada.
- Cube maps: la importación de `D3DXCreateCubeTextureFromFileInMemory` (ranura `0x2A17D04` de la tabla de
  importaciones) se redirige al `.asi`, que guarda una referencia extra de los cube maps caros y los devuelve cuando
  llegan los mismos datos (mismo dispositivo, mismo tamaño y mismo hash del contenido).
- Shaders: la importación de `D3DXCompileShader` (ranura `0x2A17CFC`) se redirige a una caché en disco, igual que en
  complete-tweaks.
- Escalones y saltos: tres llamadas del código que mueve a los personajes pasan por el `.asi`, que corrige la velocidad
  que queda después de un choque y el primer fotograma del salto según lo que dura cada fotograma.

La historia completa está en [docs/RESEARCH.md](docs/RESEARCH.md) (en inglés): cómo se midió todo, las pistas
falsas y las direcciones.

## Errores y colaboración

Si encuentras un error, algo que no funciona bien o un problema nuevo del juego, por ejemplo a tasas de FPS altas, abre
un [issue](https://github.com/MathiusSolis/indy-tweaks/issues) en este repositorio. Ayuda mucho que indiques:
- en qué nivel y en qué momento ocurre;
- a cuántos FPS juegas, y si es en Windows o Linux;
- si también pasa sin el mod;
- el archivo de registro del mod (`IndyTweaks.log`).

Si quieres corregirlo tú, las pull requests son bienvenidas. La idea es reunir las mejoras aquí, para que les sirvan a
todos.

## Relacionado

El mismo tipo de correcciones para otros juegos LEGO:
- LEGO Pirates of the Caribbean: [pirates-tweaks](https://github.com/MathiusSolis/pirates-tweaks).
- LEGO Star Wars: The Complete Saga: [complete-tweaks](https://github.com/MathiusSolis/complete-tweaks).
- LEGO Star Wars II: [trilogy-tweaks](https://github.com/MathiusSolis/trilogy-tweaks).
- LEGO Star Wars (2005): [lsw-tweaks](https://github.com/MathiusSolis/lsw-tweaks).
- LEGO Indiana Jones 2: The Adventure Continues: [indy-adventures-tweaks](https://github.com/MathiusSolis/indy-adventures-tweaks).
- LEGO Batman 2: DC Super Heroes: [lego-batman2-tweaks](https://github.com/MathiusSolis/lego-batman2-tweaks).
- The LEGO Movie Videogame: [lego-movie-tweaks](https://github.com/MathiusSolis/lego-movie-tweaks).
- LEGO Jurassic World: [lego-jurassic-world-tweaks](https://github.com/MathiusSolis/lego-jurassic-world-tweaks).
- LEGO Marvel's Avengers: [lego-marvel-avengers-tweaks](https://github.com/MathiusSolis/lego-marvel-avengers-tweaks).
- LEGO Marvel Super Heroes: [lego-marvel-super-heroes-tweaks](https://github.com/MathiusSolis/lego-marvel-super-heroes-tweaks).
- LEGO Harry Potter: Years 5-7: [lego-harry-potter-years-5-7-tweaks](https://github.com/MathiusSolis/lego-harry-potter-years-5-7-tweaks).
- LEGO Harry Potter Collection: [lego-harry-potter-collection-tweaks](https://github.com/MathiusSolis/lego-harry-potter-collection-tweaks).

## Créditos

- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader) de ThirteenAG.
- [SagaTweaks](https://github.com/rootBrz/SagaTweaks), de rootBrz (GPL-3.0), para LEGO Star Wars: The Complete Saga, que
  usa el mismo motor: ya había resuelto allí estos dos problemas de física, y su forma de hacerlo es la base de los
  arreglos de este mod.
- Herramientas: Ghidra, capstone, gdb, Linux `perf`, GNU binutils / MinGW-w64.

## Licencia

GPL-3.0-only, ver [LICENSE](LICENSE). LEGO, Indiana Jones y el juego pertenecen a sus respectivos propietarios. Este
repositorio no contiene archivos del juego.
