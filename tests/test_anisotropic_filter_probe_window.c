/* Controlled NWindow inputs; exercises the actual standalone guard, not EGL. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
typedef struct {
    uint64_t slots_configured,slots_requested;
    int is_connected,transform,sticky_transform;
    struct {int left,top,right,bottom;} crop;
} NWindow;
static int nwindowIsValid(NWindow *window){return window!=NULL;}
#include "../switch/anisotropic-filter-probe/window_contract.h"
int main(void)
{
    NWindow window={0};
    /* Actual libnx nwindowCreate connects the default window before main. */
    window.is_connected=1;
    assert(anisotropic_probe_window_available(&window));
    window.slots_configured=1;assert(!anisotropic_probe_window_available(&window));window.slots_configured=0;
    window.slots_requested=1;assert(!anisotropic_probe_window_available(&window));window.slots_requested=0;
    window.crop.right=10;assert(!anisotropic_probe_window_available(&window));window.crop.right=0;
    window.transform=1;assert(!anisotropic_probe_window_available(&window));window.transform=0;
    window.sticky_transform=1;assert(!anisotropic_probe_window_available(&window));window.sticky_transform=0;
    assert(!anisotropic_probe_window_available(NULL));
    assert(anisotropic_probe_window_available(&window));
    puts("Actual standalone window guard: connected empty default accepted, registered/requested/transformed/cropped/null rejected");
    return 0;
}
