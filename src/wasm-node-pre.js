// Emscripten --pre-js for the node build of c-to-json.
//
// THIS FILE MUTATES THE HOST PROCESS'S STANDARD STREAMS. It is correct for a
// drop-in CLI and unusable from a host process that expects to keep its own
// stdio: it walks fds 0-2 and rewrites their tty state, after which the host's
// own output can go missing. Embedding c-to-json in a larger program means
// the web build (CTJ_WASM_ENV=web), which does not include this file.
//
// Works around an Emscripten NODERAWFS bug (emscripten-core/emscripten#22264).
// NODERAWFS.createStandardStreams sets `tty: true` -- the boolean -- on fds
// 0/1/2, with the comment "to appease isatty()". The ioctl syscall then does:
//
//     if (!stream.tty) return -ENOTTY;
//     if (stream.tty.ops.ioctl_tiocgwinsz) ...
//
// `true` passes the first line and `true.ops` is undefined, so the second
// throws a TypeError that escapes into node. Any LLVM tool hits this
// immediately: Process::StandardErrColumns() asks isatty(2), is told yes, and
// asks for the terminal width, which is exactly this ioctl.
//
// The claim is also wrong on its own terms -- a CLI's stdout is usually a
// pipe -- so rather than papering over the ioctl, this makes isatty() report
// what node actually sees. Piped: `tty` goes falsy, ioctl returns ENOTTY,
// and LLVM skips the width query entirely. On a real terminal: a tty-shaped
// object with the ops the syscall expects, answering with the true size.
Module['onRuntimeInitialized'] = () => {
  let isatty;
  try {
    ({ isatty } = require('tty'));
  } catch (e) {
    return; // not node after all; leave the streams alone
  }

  const nodeStreams = [process.stdin, process.stdout, process.stderr];
  for (let fd = 0; fd < 3; fd++) {
    const stream = FS.getStream ? FS.getStream(fd) : FS.streams[fd];
    if (!stream) continue;

    if (!isatty(fd)) {
      stream.tty = null;
      continue;
    }

    const node = nodeStreams[fd];
    stream.tty = {
      ops: {
        // The syscall reads [0] as rows and [1] as columns.
        ioctl_tiocgwinsz: () => [node.rows || 24, node.columns || 80],
        ioctl_tcgets: () => ({
          c_iflag: 25856,
          c_oflag: 5,
          c_cflag: 191,
          c_lflag: 35387,
          c_cc: new Array(32).fill(0),
        }),
        ioctl_tcsets: () => 0,
      },
    };
  }
};
