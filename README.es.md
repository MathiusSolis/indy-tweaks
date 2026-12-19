# indy-tweaks

> **Hecho con IA.** Todo lo técnico de este repositorio lo hizo Claude, el asistente de IA de Anthropic: la
> ingeniería inversa, el código y la documentación. Trabajamos juntos sobre el juego en vivo: yo probé cada paso y
> decidí cómo tenía que quedar, y el resultado es el que buscaba. No revisé el código en detalle; soy programador,
> pero no especialista en bajo nivel/x86 ni en modding de juegos. Por eso dejé aquí todo lo necesario para comprobar,
> recompilar o mejorar el trabajo, por si alguien con esa experiencia quiere revisarlo o llevarlo más lejos. Ver
> [docs/RESEARCH.md](docs/RESEARCH.md) (en inglés).

[English](README.md) · **Español**

**indy-tweaks** es un mod para **LEGO Indiana Jones: The Original Adventures** (PC, versión de Steam,
`LEGOIndy.exe`). Por ahora quita los **tirones al pasar de una parte de un nivel a otra**.

Es el comienzo del mod: más adelante se sumarán otras mejoras, como la corrección para pantallas panorámicas.

## Qué corrige

### Tirones (stuttering)

> [!NOTE]
> **Los tirones no tienen que ver con la tasa de FPS en sí**, sino con cómo trabaja el juego por dentro: repite un
> trabajo pesado cada vez que carga una parte del nivel, y el dibujo tiene que esperar. Eso es lo que corrige el mod.
> Ocurren a cualquier tasa.
>
> **Probado solo a 60 FPS.** No se probó a más porque, según PCGamingWiki, por encima de esa tasa el propio juego
> tiene problemas, por ejemplo con la física. No es una limitación del mod, que no cambia la tasa de FPS ni corrige
> esos problemas.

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

**Probado a 60 FPS**, en una zona que daba un tirón en cada cruce, ida y vuelta, y en una cueva de esa misma zona que
también lo daba: después del primer cruce, ningún tirón.

#### Caché de shaders

El juego también compila sus shaders (los pequeños programas que le dicen a la tarjeta gráfica cómo dibujar cada
material) mientras se juega. indy-tweaks guarda los ya compilados en la carpeta `IndyTweaks-cache`, junto al juego,
para que las cargas siguientes se salten la compilación. En LEGO Star Wars: The Complete Saga esa compilación era una
de las causas de los tirones; en este juego no bloquea el dibujo, así que aquí solo ahorra algo de tiempo de carga.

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
1. Copia `dinput8.dll` e `IndyTweaks.asi` a la carpeta del juego, junto a `LEGOIndy.exe`.
2. **Linux / Steam Deck (Proton):** Wine solo usa un `dinput8.dll` nativo si se lo indicas. Agrega esto a las
   opciones de lanzamiento del juego en Steam:
   ```
   WINEDLLOVERRIDES="dinput8=n,b" %command%
   ```
3. Inicia el juego. `IndyTweaks.log` aparece junto al `.asi`, por ejemplo:
   ```
   IndyTweaks 0.1
   Shader compilation without the render lock + cache: on
   Cube map reuse: on
   cube map e6f218d195b14928 (1048784 bytes) built in 71.6 ms: kept for reuse
   ```

Para desinstalar, borra `IndyTweaks.asi` (y, si quieres, la carpeta `IndyTweaks-cache`; se vuelve a crear sola).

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

La historia completa está en [docs/RESEARCH.md](docs/RESEARCH.md) (en inglés): cómo se midió el tirón, las pistas
falsas y las direcciones.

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
- Herramientas: Ghidra, capstone, gdb, Linux `perf`, GNU binutils / MinGW-w64.

## Licencia

GPL-3.0-only, ver [LICENSE](LICENSE). LEGO, Indiana Jones y el juego pertenecen a sus respectivos propietarios. Este
repositorio no contiene archivos del juego.
