# animals

The game's own animals on every land where their biome is, and the user's boars, deer, bulls and sea turtles. It
changes play (`affects: play`): every player of an online game needs it in the same version, and it counts from a new
land. It is built on the Serapeum Library's herds (`serapeum_library.herds`, docs/wiki/sdk/animals.md).

## How the herds are placed

Over a land's first turns the land is read on a grid of points 40 m apart, 256 a turn, from a corner the game's own
random stream picks. Each kind takes, in the table's order, the first points whose words suit it (its biomes and
grounds, under its most slope, not water, not a figure), 300 m or more from the other herds (600 m for the predators,
500 m for the sea turtles) and 60 m from every town; its herd is made in the turn its spot is found, its size drawn
from its range by the game's stream. The game's own animals also keep about 150 m from the things the land was made
with, so a quest's animals and villagers keep their places. Once a land is done it is never placed again, and a saved
game goes on where it stopped.

## Its kinds (scripts/spec.lua)

The table and the story lands' rule are the user's (confirmed 2026-12-17); the predators stay off by default:

| Kind | Biomes | Grounds | Herd | Herds a land |
|---|---|---|---|---|
| sheep | meadow, mountain | grass | 4–6 | 2 |
| goat | mountain, meadow | grass, rock, soil | 3–4 | 1 |
| cow | meadow | grass | 3–5 | 2 |
| horse | meadow, savanna | grass | 3–4 | 1 |
| pig | forest, meadow | grass, soil, mud | 3–4 | 1 |
| zebra | savanna | grass, soil | 4–6 | 2 |
| tortoise | savanna, desert, beach | sand, soil | 1–2 | 1 |
| lion, leopard, tiger, wolf | their biomes | any | 1–4 | 1, off by default (the `predators` switch) |
| boar (on the pig) | forest, jungle | grass, soil, mud | 3–6 | 2 |
| deer (on the horse) | forest, meadow | grass | 3–5 | 2 |
| bull (on the cow) | one joins each of the land's cow flocks | | | 2 |
| sea turtle (on the tortoise) | sand by the sea | | 2 | 3, rising and sinking at the waterline |

A variant needs its model, `assets/<id>.glb`, skinned to its base's skeleton; without it, it is left out with one line.

## Its settings

The animals' amount (off, few, normal, many), the predators' switch, and a row for each kind in the object panel:
shown or not, and its own amount. A variant's row shows its model playing its base's stand clip.

## En español

Los animales del juego en cada isla según su bioma, y los jabalíes, ciervos, toros y tortugas marinas del usuario.
Cambia el juego: cuenta desde una isla nueva. Los depredadores vienen apagados por defecto.
