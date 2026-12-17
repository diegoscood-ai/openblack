-- The SDK's example of a modular model, its data stage: the Egyptian cart drawn with the mod's assets/cart/cart.glb, its look
-- only. The model is a modular pack, which the modder brings into assets/cart/: its .glb, its modular_catalog.json (format
-- bw-modular-catalog, version 1, the materials each object may take) and its textures/ folder. The user's pack,
-- user_files/mod_economia/assets/2_Natural_Economy_Mod/Done/Modular_Cart_Full_Props_v10.zip, is one: its
-- Cart_Full_Props_v10.glb copied in as assets/cart/cart.glb, beside its catalog and textures. Without the file the cart
-- looks as the original's.
sdk.define.replace_mesh("BuildingEgyptianCart", "assets/cart/cart")
