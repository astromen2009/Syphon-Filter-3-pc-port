# Syphon Filter 3 PC

[English](README.md) | Español | [Русский](README_RU.md)

Versión 0.9.2b, Windows 10/11 de 64 bits.

Youtube:

[![Ver el vídeo](https://img.youtube.com/vi/xkTZhP7I7t4/hqdefault.jpg)](https://www.youtube.com/embed/xkTZhP7I7t4)

Este proyecto ejecuta el Syphon Filter 3 original de PlayStation (el ejecutable `SCUS_946.40` del disco USA) y lo dibuja con un renderizador nativo de PC. La campaña es la del juego: la IA, las misiones, el combate y las animaciones son las originales. Lo que cambia es la imagen, los controles y lo que se añade alrededor: multijugador, mapas, armas, personajes y un editor.

Hace falta tu propia copia del juego (disco USA en `.bin` + `.cue`). Aquí no se incluye la imagen del disco ni sus modelos, texturas, músicas o vídeos.

| Programa | Qué es |
|---|---|
| `sf3_nativo.exe` | El juego: campaña, minijuegos y 2 jugadores en pantalla partida |
| `sf3_multijugador.exe` | Modo Multijugador, hasta 6 jugadores por red local o red virtual |
| `sf3_editor.exe` | Editor de mapas |

## Novedades de la 0.9.2b

- **Truco Invulnerable**: caerte de un sitio alto ya no te mata ni cierra el juego. Un vacío sin fondo sí te mata.
- **Rueda de armas**: las armas desactivadas en la partida ya no asoman un instante ni entorpecen el cambio.
- **VS clásico**: cambiar de arma con la rueda del ratón ya no separa la partida entre los dos jugadores.
- **Last Man Standing**: Girdeux va a por el jugador que tiene delante, también en la segunda partida seguida y con varios jugadores, y apunta hacia arriba a quien está en el pedestal.
- **Freedom Memorial**: el pedestal central se trepa con Triángulo, como en Syphon Filter 1.
- **Personaje nuevo**: Girdeux con el visor levantado, al lado de Anton Girdeux en la lista (no disponible en Last Man Standing).
- **En el Multijugador, todos necesitan la 0.9.2b y el `data.pak` nuevo.** No la mezcles con la 0.9.2: la lista de personajes ha cambiado.

## Novedades de la 0.9.2

**Rendimiento**
- La emulación gasta bastante menos procesador: traduce a código nativo las partes del juego que más se repiten.
- El dibujo de escenarios, personajes y efectos es más ligero. En la prueba de la misión de la nieve, el trabajo del procesador por imagen bajó de 5,07 a 3,04 ms.
- Menos tirones al empezar cada misión, durante los vídeos y en portátiles con batería.

**Armas**
- El menú de armas (Select) ya no salta, no deja huecos ni coloca iconos en la casilla equivocada, y no se queda atascado.
- Lanzallamas rehecho a partir del de Syphon Filter 2: chorro, fuego en el suelo, sonidos y llama piloto (solo en 1 jugador, con los trucos).
- Armas nuevas de Syphon Filter 1: escopeta de combate, revólver JYG .357 y Super-G con su mira original.
- Arreglos de munición, de los iconos del HUD y de varias armas que no hacían daño o sonido a otros jugadores.

**Mapas añadidos**
- Los 20 mapas de 2 jugadores de Syphon Filter 2, en el Multijugador, en 2 jugadores y en el editor.
- Georgia Street, la calle de la primera misión de Syphon Filter 1, para el Multijugador.
- Freedom Memorial (Syphon Filter 1), normal e Insane, para el modo Last Man Standing.
- Nombres, imágenes y textos de carga en inglés, español y ruso.

**Mecánicas añadidas**
- Trepar por ventanas, contenedores, cajas y bordes de Georgia Street, y puertas de cristal que se rompen al cruzarlas corriendo.
- Cristales, objetos rotos y marcas de bala que se ven igual en la pantalla de todos los jugadores.
- Enemigo controlado por el juego en Last Man Standing: Girdeux, con lanzallamas, mochila que explota y fases de furia.
- Nieve y vaho en las Rocosas de Colorado, reaparición con cámara a la espalda y modo espectador.

**Modo Multijugador** (nuevo)
- Hasta 6 jugadores: Todos contra todos, Equipos, Last Man Standing y VS clásico.
- Más abajo se explica cómo jugar.

**2 jugadores en pantalla partida**
- Ahora se dibuja de forma nativa, lado a lado o arriba y abajo, con cualquier combinación de mandos y teclados.
- Pasa de 10 a 30 mapas.

**Editor de mapas** (nuevo)
- Mueve salidas, cajas, armas y objetos, quita paredes y añade muros. El mapa se envía solo a los demás al jugar.

**Trucos**
- Arreglado el modo Invulnerable: ahora protege también de explosiones, granadas, gas y disparos a la cabeza, que antes seguían matando.
- Truco nuevo de munición infinita.

**Imagen, idiomas y otros**
- Filtro CRT opcional (líneas de monitor o televisor curvado), nieve más natural y vídeos más nítidos.
- Traducción rusa nueva, con los textos de ViT Co.
- Retratos nuevos y texturas corregidas en los personajes añadidos.
- El lanzador permite buscar el disco. Se pueden cargar partidas que antes fallaban.
- Los datos opcionales quedan en solo dos archivos: `idiomas.pak` y `data.pak`.

## Características

- Resolución interna libre, antialiasing MSAA/SMAA y pantalla ancha Hor+.
- PGXP: sin vértices temblando ni texturas deformadas, con z-buffer real.
- El juego mantiene su velocidad original en su propio hilo y la imagen se interpola a la frecuencia del monitor.
- Mira AU300 rehecha: la vista de rayos X dibuja la escena real con la misma cámara, sin retraso.
- Iluminación del escenario, fogonazos, humo, sangre, cristales, chispas, marcas de bala, nieve, vaho y visión nocturna.
- Ratón 1:1 para apuntar, teclado y mando configurables, movimiento clásico o moderno.
- Banco de armas: cualquier arma en cualquier misión con su modelo, foto y sonido (truco Todas las armas).
- Textos y voces se eligen por separado: inglés, español y ruso.
- Lanzador de Windows, opciones del PC (F12), tarjeta de memoria en archivos y menú principal en alta calidad.

La lista completa está en [CARACTERISTICAS.txt](CARACTERISTICAS.txt).

## Cómo jugar

1. Pon el disco USA (`.bin` + `.cue`) en una carpeta, por ejemplo `SYPHON3\`.
2. Copia este proyecto dentro, por ejemplo `SYPHON3\SF3_PC\`.
3. Abre `bin\sf3_nativo.exe`. Busca el disco en su carpeta y en las de arriba; también puedes elegirlo en Configuración.

La resolución, el idioma, los controles y lo demás se configuran en el lanzador. En la partida, F12 abre las opciones del PC (ahí están también los trucos), Esc abre el menú de pausa del juego y Alt+Enter cambia a pantalla completa.

## Modo Multijugador

No hay servidor: los jugadores se conectan directamente entre ellos.

- **En la misma red local**, la sala aparece sola en la lista.
- **A distancia**, todos instalan un programa de red virtual (Radmin VPN, ZeroTier o Tailscale) y entran en la misma red. La sala sale en la lista, o se entra con *Unirse por IP*.

1. Todos abren `sf3_multijugador.exe` y lo permiten en el cortafuegos de Windows (puerto UDP 27960).
2. Uno crea la partida y elige modo, mapa y reglas. Los demás entran, eligen personaje y se ponen listos.
3. El anfitrión empieza la partida.

| Modo | Jugadores | Descripción |
|---|---|---|
| Todos contra todos | 2 a 6 | Gana quien llegue a los puntos elegidos |
| Equipos | 2 a 6 | Con o sin fuego amigo |
| Last Man Standing | 1 a 6 | Sobrevive a Girdeux en Freedom Memorial |
| VS clásico | 2 y hasta 4 espectadores | El modo de 2 jugadores del juego, por red |

Se pueden ajustar puntos, vidas, tiempo, blindaje, munición, armas, reaparición y disparos a la cabeza. Todos necesitan la misma versión, el disco USA y el mismo `data.pak`. Cada uno puede jugar con su idioma. Tab muestra el marcador.

## Editor de mapas

Abre `bin\sf3_editor.exe`, elige un mapa y crea una copia multijugador; el original no se toca. Se guarda en `mapas_editor\`, junto al programa, y `sf3_multijugador.exe` la usa cuando eres el anfitrión. Los menús del editor están en español.

## Datos opcionales

Algunas funciones necesitan datos que no se distribuyen en este repositorio. Van junto al exe o en una de las tres carpetas de arriba. Sin ellos se juega igual, en inglés y con lo que trae el disco.

| Archivo | Contenido |
|---|---|
| `idiomas.pak` | Textos y voces en español y ruso, audio en español de los vídeos |
| `data.pak` | Armas, personajes, sonidos, voces propias, mapas añadidos, imágenes de los mapas y vídeo del menú en HD |

`data.pak` sustituye a `armas.pak`, `personajes.pak` y `m_media.pak` de la 0.9.1. Esos archivos antiguos siguen valiendo si no hay `data.pak`, pero no llevan los mapas ni las armas nuevas.

Si tienes los archivos sueltos, `bin\CREAR_PAKS.bat` crea los dos paquetes. Un archivo suelto con el mismo nombre siempre tiene prioridad sobre el del paquete.

## Carpetas

```
bin/                 listo para jugar: los tres programas, SDL2.dll y utilidades
source/
  apps/sf3_nativo/   juego y multijugador: ventana, renderizador, menús, red, lanzador
  apps/sf3_editor/   editor de mapas
  src/, include/     emulación del R3000, SPU/CD, disco y formatos
  decomp/            funciones reescritas en C y traductor del código del juego
  third_party/       PsyCross, Dear ImGui, stb_vorbis
  build.ps1          script de compilación
```

## Compilar

Se compila en Windows con [llvm-mingw](https://github.com/mstorsjo/llvm-mingw). Hacen falta también los archivos de desarrollo de SDL2 (mingw), OpenAL Soft, Python 3 y tu disco USA:

```powershell
cd source
powershell -ExecutionPolicy Bypass -File build.ps1 -Disc "D:\SF3\Syphon Filter 3 (USA).cue" -LlvmMingw D:\tools\llvm-mingw -Sdl2 D:\tools\SDL2 -OpenAL D:\tools\openal-soft
```

El disco se usa la primera vez para traducir a C el código del juego. Esa traducción no está en el repositorio: cada uno la genera con su copia. Los programas ya compilados sí la llevan dentro. Con `-Only game`, `-Only multiplayer` u `-Only editor` se compila solo una parte.

## Créditos

- **ViT Co**, por la traducción al ruso. ¡Muchas gracias!
- PsyCross del REDRIVER2 Project (MIT), base del renderizador de PC
- Dear ImGui de Omar Cornut (MIT), interfaz del editor
- pl_mpeg de Dominic Szablewski (MIT), vídeo del menú
- stb_vorbis de Sean Barrett (dominio público / MIT)
- SDL2 (zlib)

Syphon Filter es una marca de Sony Interactive Entertainment. Este es un proyecto de aficionados sin relación con Sony ni con Bend Studio.

Para portear el juego se utilizó inteligencia artificial (IA) como recurso.
