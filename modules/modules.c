/* MiniSharp2 - the list of modules built into this application. A new module adds its register function here
 * (and its folder modules/<name>/ is picked up by the Makefiles on its own). */
#include "modules.h"
#include "ms.h"
#include "iso/iso.h"

void modules_register_all(void) {
    iso_register();             /* using Iso; – isometric worlds (modules/iso) */
}
