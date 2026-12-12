# The economy mod: what the SDK covers and what it lacks

## Summary

The user's economy and society mod (its design guide v0.43, kept outside the tree with its assets) needs a set of SDK
pieces before it can be written as the dependent `econ_*` mods of [D17](api.md#between-mods-d17). This page lists each
of its features, what the SDK already gives it, the API piece still missing, its size, and the order the pieces come in.
The first missing piece, the towns' stores, is the car sdk-town-stores.

## The original

The original's towns keep one kind of food and one of wood, in their storage pit (its food pile and five wood piles),
which villagers carry in and take from; it has a trader job (`NormalTrader`) with no trade rules behind it, a workshop
that makes scaffolds, and no goods, carts, markets or production chains
([towns](../beings/towns.md)).

## openblack

### What the SDK gives today

- Data: the `data` table's `base:` rows of buildings, animals and vegetation, `data.copy` variants ([game data](game-data.md)).
- Things: animal variants made in play (`sdk.world.make`, `make_flock`, `join_flock`), their own meshes on the original
  skeletons; `kind_of`, `flock_of`, `place_of`, `towns`, `land`, `ground` ([the API](api.md)).
- State: a mod's record and its components of whole numbers on any thing, saved in the side file; settings `local` and
  `play`; calls between mods (`sdk.mods.get`), the load order by `requires`.
- Time and events: `sdk.on.turn`, `nth_turn` (the economic day is `nth_turn(12000)`), `made`, `gone`, `day`.
- Looks: replaced meshes, modular models (`set_slot`, `set_material`, the packs' `modular_catalog.json`), plants.

### The features and their gaps

| Feature (guide section) | What the SDK covers | Missing API piece | Size | Order |
|---|---|---|---|---|
| Typed goods: the eight cultures' crops, meats and manufactures, kept by town and house (2, 3, 4.1) | components on towns and houses hold typed stocks; records; the day hook | the bridge to the game's own food and wood: read a town's store, change it, move it between towns (sdk-town-stores) | S, about 400 lines | **1** |
| Storehouses: the stock real, the town's pit (4, 9.2) | the pit is the game's; its look per stock with modular slots (`set_slot`) | sdk-town-stores, then the pit's slots chosen from a component (drawing only) | S | 1, then 6 |
| Trade between tribes: orders settled on arrival (5.1) | the order as a component on the trader; `towns`, `place_of` | sdk-town-stores' atomic move; a living sent to a place and its arrival or death as events (`sdk.world.send`, `sdk.on.arrived`, `gone`'s why) | M, about 900 lines | **2** |
| The trader disciple (5.1, 9.1) | none: villagers' jobs are the game's | a villager's job given and read (`set_job`, `job_of`), and the decision hook of D18 at the villager's next task | M | **3** |
| Carts with modular sub-meshes (4.2, 4.3, 5.1) | the cart's model and its slots and materials (sdk-slots, `example_cart`) | a cart that follows its trader: a thing of a mod's kind carried along a living (`sdk.world.attach`), its 15 days in a component | M | 4 |
| New animals and cultural livestock (2.2) | boar, deer, bull as variants with herds (`animales_nuevos`); traits planned (sdk-traits) | a flock's owner house and its count by house (components); slaughter as an act (`sdk.world.kill` with its why) | S | 5 |
| New and changed buildings: market, tavern, charcoal burner, workshops, house annexes (4.4, 5.1, 7) | replaced meshes (D9); building rows in `data` | building variants made in play (`sdk.world.make` for buildings, on a scaffold), and a building's state read; the scaffold costs of section 7 as data | L, about 1500 lines | 6 |
| Production chains: workshops, charcoal, carpentry lots (4.1 to 4.4) | the day hook, components for stocks and timers, the town's wood through sdk-town-stores | the workers' presence: which villagers work at a building (`workers_of`); the rest is the mod's own Lua | S, after 3 and 6 | 7 |
| Households, happiness and levels (3) | components per house and villager; the day hook | what a villager ate (an `ate` event with the food), a house's residents (`residents_of`) | M | 8 |
| Divine actions: the Food miracle split by culture (6) | none | a hook at the miracle's food made (D18's modifier point), its town and amount | S | 9 |
| Cultural technologies (8) | traits and data rows for some | each its own hook (rice terraces, boats, sacrifice power...); after the pieces above | L each | later |

Sizes: S below about 500 lines with tests, M below 1000, L more. Every piece keeps the game identical without mods: a
host function is reached only from a mod's call, and the hooks cost one check when no mod registers them.

### The order

The stores come first: every other feature moves or makes goods, and the game's villagers eat only the food in the
town's store, so the mod's typed stocks must be able to land there. Trade (2) and the trader (3) follow, as the user's
first wish of the mod; then carts (4), the livestock's ownership (5), the buildings (6), and the production that rests
on them (7); households (8) and the miracle (9) last, as they need the villagers' eating and the miracles' hooks.

### General pieces, and the economy paused

The user's choice (2026-12-11): the SDK is tested first with the simple mods (grass, the plants, the new animals); the
economy mod itself waits. The pieces built meanwhile are **general**, for any mod's needs:

- **general**: the towns' stores (sdk-town-stores) and a living sent with its arrival (sdk-send), done; sending saved
  in the side file and a walk the game breaks told as `lost` with why `"interrupted"` (sdk-sent-saved), done;
- **general**: a villager's job read and set (sdk-villager-job, done); D18's decision hook at its next task
  (sdk-decide, done: `sdk.on.decide`);
- **general**: building variants made on a scaffold;
- **general**: livestock owned by a house: any thing given an owner, kept through saves, and a flock's members
  (sdk-owners, done); a house's count is then `#sdk.world.owned_by(house)`.

The economy's own rows above wait for the user.

## Pending

- Each row above, as its own car. The first, sdk-town-stores, is pushed: `sdk.world.stores`, `change_stores` and
  `move_stores` ([the API](api.md)); the second, sdk-send, too: `sdk.world.send`, `release`, `sdk.on.arrived` and
  `sdk.on.lost`.
