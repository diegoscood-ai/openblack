# Tu primer mod sobre la Serapeum Library

> **En reconstrucción, no vigente.** El SDK se está rehaciendo por etapas (usuario, 2026-12-22); esta página
> lo describe antes de rehacerlo. El estado está en [la página del SDK](README.md).

## Summary

Un recorrido paso a paso por un mod pequeño de hierba hecho a partir de la plantilla (`examples/mods/template`): su
carpeta, su manifiesto, una fila de la tabla de hierba a partir de una imagen, sus ajustes, una prueba, y qué leer
cuando algo se rechaza. En inglés: [first-mod.md](first-mod.md). Las páginas completas: [la guía](guide.md),
[mods](mods.md), [la API](api.md), [bibliotecas](libraries.md), [hierba](grass.md).

## The original

El original no tiene mods. Todo esto es de openblack, y solo funciona con el cargador de mods y el mod activado.

## openblack

### 1. La carpeta

Copia `examples/mods/template` en la carpeta `Mods/` del juego y renómbrala con el id de tu mod, por ejemplo
`my_meadow` (minúsculas, dígitos y `_`). Deja solo lo que necesites:

```
Mods/my_meadow/
  mod.txt            el manifiesto
  settings.lua       los ajustes
  data.lua           la etapa de datos: lo que el mod añade
  control.lua        la etapa de control: el saludo de cada día de la plantilla
  scripts/greeting/  el módulo propio de la plantilla, requerido como "greeting"
  assets/Meadow_grass_1_2P.png la imagen de las matas
  tests/greeting.lua tus pruebas
  text/en.txt, text/es.txt     las palabras que muestra la pestaña Mods
```

### 2. mod.txt

```
id: my_meadow
name: My meadow
version: 1.0.0
api: 1
requires: serapeum_library
affects: look
online: client
```

`api` es el nivel del SDK; un mod con scripts y otro nivel se rechaza. `affects: look` dice que solo cambia el dibujo;
el SDK le rechaza entonces toda llamada que cambie el juego, así que puede usarse solo en línea (`online: client`). Un
mod que cambia el juego dice `affects: play` (ver [mods](mods.md#the-manifest-modtxt)).

### 3. La hierba, en data.lua

La hierba es una fila de la tabla `grass` de la etapa de datos, que se rellena campo a campo como cualquier fila:

```lua
local meadow = data.grass.meadow
meadow.pictures = "Meadow_grass_1_2P.png" -- archivos de assets/ del mod, hasta 3
meadow.height_min = 45                     -- centímetros, de 5 a 500
meadow.height_max = 85
meadow.density = 200                       -- matas por 100 metros cuadrados, de 1 a 6400
```

El juego dibuja sus matas sobre toda la tierra alrededor de la cámara, ninguna en el agua, mecidas por el viento y
dobladas por la mano según los ajustes de naturaleza de la Serapeum Library. Por ahora solo se dibuja la primera fila
de hierba de todos los mods; un campo desconocido o un valor fuera de su rango se dice en el registro, una línea cada
uno, y se deja fuera ([hierba](grass.md)). Las especies de plantas hechas a partir de imágenes se quitaron el
2026-12-23 y vuelven con las etapas del SDK.

### 4. Los ajustes

`settings.lua` devuelve los ajustes del mod, que la pestaña Mods muestra en su página de ajustes. El de la plantilla
es un interruptor:

```lua
local ui = require("serapeum_library.settings")
return {
	ui.toggle({ id = "say_hello", default = true, label = "Say hello each day" }),
}
```

Un mod lee sus valores con `sdk.settings.get("say_hello")` ([ajustes](mods.md#settings-d22)); la biblioteca hace
también entradas `section`, `slider`, `choice`, `set` y `list` ([bibliotecas](libraries.md)). Las palabras de las
etiquetas van en `text/en.txt` y `text/es.txt` como `setting.<id> = ...`.

### 5. Una prueba

Un archivo de `tests/` devuelve una tabla de funciones; `sdk.test.equal(real, esperado)` hace fallar una con su archivo
y su línea:

```lua
local greeting = require("greeting")
return {
	a_day_has_its_line = function()
		sdk.test.equal(greeting.line(3), "Hello from the template mod, on day 3")
	end,
}
```

Las pruebas corren en un estado nuevo del mod, en la ejecución de pruebas de openblack (`ModLoader_RunTests`;
[mods](mods.md)).

### 6. Cuando algo se rechaza

Arranca el juego y abre la pestaña Mods del menú Escape: la fila de tu mod tiene una señal. ✅ funciona; ⚠️ espera un
reinicio (o un ajuste de juego para la próxima tierra); ⛔ no puede funcionar, y el puntero encima dice por qué
("Missing: serapeum_library", un archivo rechazado, el primer error). Un clic en la señal, o el botón Debug, abre el
panel con los errores y avisos de cada mod, con `Export`. En cada arranque el juego escribe además
`<perfil>/mods_report.txt`: "all mods OK", o el estado de cada mod, sus errores y avisos, y las últimas 40 líneas del
cargador ([el informe de mods](mods.md#the-mods-report)).

## Pending

Ninguno.
