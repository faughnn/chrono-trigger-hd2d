/* Compile with input/controls.c and discard unrelated functions at link time. */
#include <assert.h>
#include <stdio.h>
#include "input/controls.h"

int main(void)
{
    nshvc_input input = {0};
    controls_defaults();
    assert(!controls_view_pressed(&input));
    input.controller[3].pressed = NSHVC_CTL_RS;
    assert(!controls_view_pressed(&input));
    input.controller[3].on = 1;
    assert(controls_view_pressed(&input));  /* tap between updates */
    input.controller[3].pressed = 0;
    input.controller[3].buttons = NSHVC_CTL_RS;
    assert(!controls_view_pressed(&input)); /* held or connected with R3 down */
    input.controller[3].pressed = NSHVC_CTL_LS;
    assert(!controls_view_pressed(&input));
    input.controller[3].pressed = NSHVC_CTL_RS;
    controls_bind_control(ACTION_CONFIRM, NSHVC_CTL_RS);
    assert(!controls_view_pressed(&input));
    input.keys_pressed['H' >> 5] = 1u << ('H' & 31);
    assert(controls_view_pressed(&input));
    controls_bind_key(ACTION_MENU, 'H');
    assert(!controls_view_pressed(&input));
    controls_bind_control(ACTION_CONFIRM, NSHVC_CTL_SOUTH);
    assert(controls_view_pressed(&input));
    input.controller[3].pressed = 0;
    assert(!controls_view_pressed(&input));
    puts("View controls OK: R3, H, hold, tap, disconnected pad and independent remaps");
}
