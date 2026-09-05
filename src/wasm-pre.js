// Emscripten --pre-js for the browser build of c-to-json.
//
// Clang has no notion of "installed"; it locates its resource directory --
// the one holding stddef.h, stdarg.h and friends -- by taking argv[0] and
// walking to ../lib/clang/<major>. Natively argv[0] is the real executable
// path. In a browser there is no executable, and Emscripten defaults argv[0]
// to a placeholder, so the walk lands nowhere and every parse fails on a
// missing <stddef.h>.
//
// Claiming the conventional install path fixes it without any special-casing
// in the tool: the headers are preloaded into MEMFS at /usr/lib/clang/<major>
// (see cmake/WasmLink.cmake), and this makes clang look there.
Module['thisProgram'] = '/usr/bin/c-to-json';
