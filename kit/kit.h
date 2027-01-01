/* The whole toolkit in one line:  #include "kit.h"
 * A game pays only for what it uses. MAKE-A-GAME.md explains every function. */
#ifndef KIT_H
#define KIT_H
#include "cart.h"
#if __has_include("assets.h")                                            /* written by the build when a game has pictures or other files */
#include "assets.h"
#ifndef KIT_RING
#define KIT_RING 40000                                                   /* room for pictures in memory; define your own before the include */
#endif
#endif
#include "kit_load.h"
#include "kit_text.h"
#include "kit_save.h"
#include "kit_keys.h"
#include "kit_draw.h"
#endif
