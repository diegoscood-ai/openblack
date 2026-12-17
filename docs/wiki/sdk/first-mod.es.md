# Tu primer mod sobre la Serapeum Library

## Summary

Un recorrido paso a paso por un mod pequeño de plantas hecho a partir de la plantilla (`examples/mods/template`): su
carpeta, su manifiesto, una página de ajustes con un preajuste y un panel de objetos, una planta a partir de una
imagen, una prueba, y qué leer cuando algo se rechaza. En inglés: [first-mod.md](first-mod.md). Las páginas completas:
[la guía](guide.md), [mods](mods.md), [la API](api.md), [bibliotecas](libraries.md), [plantas](plants.md).

## The original

El original no tiene mods. Todo esto es de openblack, y solo funciona con el cargador de mods y el mod activado.

## openblack

### 1. La carpeta

Copia `examples/mods/template` en la carpeta `Mods/` del juego y renómbrala con el id de tu mod, por ejemplo
`my_meadow` (minúsculas, dígitos y `_`). Deja solo lo que necesites:

```
Mods/my_meadow/
  mod.txt            el manifiesto
  settings.lua       la página de ajustes
  data.lua           la etapa de datos: lo que el mod añade
  scripts/spec.lua   tu propio módulo, requerido como "my_meadow.spec" (el id del mod, luego el archivo)
  assets/Meadow_grass_1_2P.png la imagen de la planta
  tests/spec.lua     tus pruebas
  text/en.txt, text/es.txt     las palabras que muestra la página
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

### 3. La planta, en data.lua

El nombre de la imagen dice qué es: `<Palabras>_<nombre>_<N>P.png`, primero sus palabras (`Meadow`), después su nombre,
después sus planos (`2P`, dos planos cruzados). En `scripts/spec.lua`, la tabla de especies (`serapeum_library.kinds.listed`):

```lua
return {
	group = "meadow",                                      -- el grupo de ajustes en que están sus especies
	kinds = {
		-- un archivo <Palabras>_grass_<más>_<N>P.png es esta especie: 4 por celda en Normal, de 0,6 a 1,2 m, en la hierba del prado
		{ word = "grass", density = 4, size = { 600, 1200 }, biomes = { "meadow" }, grounds = { "grass" } },
	},
}
```

y `data.lua`:

```lua
require("serapeum_library.kinds").listed(require("my_meadow.spec"))
```

La imagen es una especie, `my_meadow:meadow_grass_1`; más imágenes de hierba comparten sus números. Un nombre cuyas
palabras no significan nada, o que no nombra ninguna especie de la tabla, se imprime como `left out` con el motivo ([bibliotecas](libraries.md), [plantas](plants.md)).

### 4. La página de ajustes

`settings.lua` devuelve la página. Un preajuste cambia otros ajustes a la vez, y un panel de objetos muestra las
especies del mod como filas con sus miniaturas:

```lua
local ui = require("serapeum_library.settings")
return {
	ui.preset({ id = "preset", values = { "sparse", "normal", "lush" }, default = "normal",
	            presets = { sparse = { all_density = 50 }, lush = { all_density = 150 } } }),
	ui.slider({ id = "all_density", min = 0, max = 200, step = 10, default = 100, label = "Amount (%)" }),
	ui.objects({ id = "kinds", items = { "meadow_grass_1" }, preview = "plant",
	             pictures = { meadow_grass_1 = "assets/Meadow_grass_1_2P.png" },
	             fields = { enabled = { type = "toggle", default = true, label = "Shown" } } }),
}
```

`all_density` es la cantidad propia del mod, y `<lista>.<especie>.enabled` el interruptor de una especie, tal como los
lee el motor ([ajustes](mods.md#settings-d22)). Las palabras de las etiquetas van en `text/en.txt` y `text/es.txt` como
`setting.<id> = ...`.

### 5. Una prueba

Un archivo de `tests/` devuelve una tabla de funciones; `sdk.test.equal(real, esperado)` hace fallar una con su archivo
y su línea:

```lua
local spec = require("my_meadow.spec")
return {
	grass_is_four_a_cell = function()
		sdk.test.equal(spec.kinds[1].density, 4)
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
