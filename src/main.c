/*
 * This file is part of the MicroPython project, http://micropython.org/
 *
 * The MIT License (MIT)
 *
 * Copyright (c) 2022 Damien P. George
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in
 * all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
 * THE SOFTWARE.
 */

#include <stdio.h>
#include <stdlib.h>
#include <emscripten.h>
#include <emscripten/stack.h>

#include "py/gc.h"
#include "py/compile.h"
#include "py/mperrno.h"
#include "py/mphal.h"
#include "py/runtime.h"
#include "py/stackctrl.h"
#include "shared/readline/readline.h"
#include "shared/runtime/gchelper.h"
#include "shared/runtime/pyexec.h"
#include "drv_system.h"
#include "drv_display.h"
#include "modmicrobit.h"
#include "microbithal_js.h"
#include "ports/nrf/modules/os/microbitfs.h"

// Set to true if a soft-timer callback can use mp_sched_exception to propagate out an exception.
bool microbit_outer_nlr_will_handle_soft_timer_exceptions;

void microbit_pyexec_file(const char *filename);

bool stop_requested = 0;

void mp_js_request_stop(void) {
    stop_requested = 1;
}

void mp_js_force_stop(void) {
    emscripten_force_exit(0);
}

// Main entrypoint called from JavaScript.
// Calling mp_js_request_stop allows Ctrl-D to exit, otherwise Ctrl-D does a soft reset.
// As we use asyncify you can await this call.
void mp_js_main(int heap_size) {
    while (!stop_requested) {
        microbit_hal_init();
        microbit_system_init();
        microbit_display_init();

        // MP_STACK_CHECK measures Emscripten's stack in linear memory
        // (STACK_SIZE), but C recursion also consumes the browser's own call
        // stack, which is not ours to size and runs out first: Chrome throws
        // a RangeError with about 128 KB of the linear stack used by
        // recursive generators in the debug firmware. Limit well below that
        // so deep recursion is a RuntimeError, as on the device.
        mp_stack_set_top((void *)emscripten_stack_get_base());
        mp_stack_set_limit(64 * 1024);

        #if MICROPY_ENABLE_GC
        char *heap = (char *)malloc(heap_size * sizeof(char));
        gc_init(heap, heap + heap_size);
        #endif

        #if MICROPY_ENABLE_PYSTACK
        static mp_obj_t pystack[1024];
        mp_pystack_init(pystack, &pystack[MP_ARRAY_SIZE(pystack)]);
        #endif

        mp_init();

        if (pyexec_mode_kind == PYEXEC_MODE_FRIENDLY_REPL) {
            const char *main_py = "main.py";
            if (mp_import_stat(main_py) == MP_IMPORT_STAT_FILE) {
                // exec("main.py")
                microbit_pyexec_file(main_py);
            } else {
                // from microbit import *
                mp_import_all(mp_import_name(MP_QSTR_microbit, mp_const_empty_tuple, MP_OBJ_NEW_SMALL_INT(0)));
            }
        }

        for (;;) {
            if (pyexec_mode_kind == PYEXEC_MODE_RAW_REPL) {
                if (pyexec_raw_repl() != 0) {
                    break;
                }
            } else {
                if (pyexec_friendly_repl() != 0) {
                    break;
                }
            }
        }

        mp_printf(MP_PYTHON_PRINTER, "MPY: soft reboot\n");
        //microbit_soft_timer_deinit();
        microbit_hal_deinit();
        gc_sweep_all();
        mp_deinit();
        free(heap);
    }
}

static void microbit_display_exception(mp_obj_t exc_in) {
    // Building the message is inside the handler as well as showing it: it
    // allocates and can run user code via the exception argument's __str__.
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        // Construct the message string ready for display.
        mp_uint_t n, *values;
        mp_obj_exception_get_traceback(exc_in, &n, &values);
        vstr_t vstr;
        mp_print_t print;
        vstr_init_print(&vstr, 50, &print);
        #if MICROPY_ENABLE_SOURCE_LINE
        if (n >= 3) {
            mp_printf(&print, "line %u ", values[1]);
        }
        #endif
        if (mp_obj_is_native_exception_instance(exc_in)) {
            mp_obj_exception_t *exc = MP_OBJ_TO_PTR(exc_in);
            mp_printf(&print, "%q ", exc->base.type->name);
            if (exc->args != NULL && exc->args->len != 0) {
                mp_obj_print_helper(&print, exc->args->items[0], PRINT_STR);
            }
        }

        // Show the message, and allow ctrl-C to stop it.
        mp_hal_set_interrupt_char(CHAR_CTRL_C);
        microbit_display_show((void *)&microbit_const_image_sad_obj);
        mp_hal_delay_ms(1000);
        microbit_display_scroll(vstr_null_terminated_str(&vstr));
        vstr_clear(&vstr);
        nlr_pop();
    } else {
        // Uncaught exception, just ignore it.
    }
    mp_hal_set_interrupt_char(-1); // disable interrupt
    mp_handle_pending(false); // clear any pending exceptions (and run any callbacks)
}

void microbit_pyexec_file(const char *filename) {
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        // Parse and comple the file.
        mp_lexer_t *lex = mp_lexer_new_from_file(qstr_from_str(filename));
        qstr source_name = lex->source_name;
        mp_parse_tree_t parse_tree = mp_parse(lex, MP_PARSE_FILE_INPUT);
        mp_obj_t module_fun = mp_compile(&parse_tree, source_name, false);

        // Execute the code.
        mp_hal_set_interrupt_char(CHAR_CTRL_C); // allow ctrl-C to interrupt us
        mp_call_function_0(module_fun);
        MP_STATE_THREAD(gc_lock_depth) = 0;
        mp_hal_set_interrupt_char(-1); // disable interrupt
        mp_handle_pending(true); // handle any pending exceptions (and any callbacks)
        nlr_pop();
    } else {
        // Handle uncaught exception.

        // The program may have ended with the heap locked via
        // micropython.heap_lock(), which would leave reporting the exception
        // and then the REPL unable to allocate.
        MP_STATE_THREAD(gc_lock_depth) = 0;
        mp_hal_set_interrupt_char(-1); // disable interrupt
        mp_handle_pending(false); // clear any pending exceptions (and run any callbacks)

        mp_obj_t exc_type = MP_OBJ_FROM_PTR(((mp_obj_base_t *)nlr.ret_val)->type);
        if (!mp_obj_is_subclass_fast(exc_type, MP_OBJ_FROM_PTR(&mp_type_SystemExit))) {
            // Print exception to stdout. Printing can itself raise, e.g. from
            // a user-defined __str__, and there is no outer handler here, so
            // that would otherwise reach nlr_jump_fail and exit the runtime.
            nlr_buf_t print_nlr;
            if (nlr_push(&print_nlr) == 0) {
                mp_obj_print_exception(&mp_plat_print, MP_OBJ_FROM_PTR(nlr.ret_val));
                nlr_pop();
            } else {
                mp_printf(&mp_plat_print, "\n");
            }

            // Print exception to the display, but not if it's KeyboardInterrupt.
            if (!mp_obj_is_subclass_fast(exc_type, MP_OBJ_FROM_PTR(&mp_type_KeyboardInterrupt))) {
                microbit_display_exception(MP_OBJ_FROM_PTR(nlr.ret_val));
            }
        }
    }
}

void nlr_jump_fail(void *val) {
    printf("FATAL: uncaught NLR %p\n", val);
    exit(1);
}

static void gc_scan_func(void *begin, void *end) {
    gc_collect_root((void **)begin, (void **)end - (void **)begin + 1);
}

void gc_collect(void) {
    gc_collect_start();
    emscripten_scan_stack(gc_scan_func);
    emscripten_scan_registers(gc_scan_func);
    gc_collect_end();
}
