/* openblack: Lua makes two things from the time and from addresses, which differ between machines and between runs.
 * Both are fixed here, so that mods compute the same on every machine (docs/wiki/sdk/sandbox-and-determinism.md).
 * This header is forced into every Lua source file before anything else (CMakeLists.txt). */
#ifndef OPENBLACK_LUA_DETERMINISM_H
#define OPENBLACK_LUA_DETERMINISM_H

/* The seed of the string hashes, which Lua otherwise makes from the time and the new state's address */
#define luai_makeseed(L) ((unsigned int)0x6f62u)

/* The pivot of table.sort's large partitions, which Lua otherwise makes from clock() and time() */
#define l_randomizePivot() 0u

#endif
