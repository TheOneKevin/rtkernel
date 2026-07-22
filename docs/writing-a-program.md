# Writing a user program

This is a guide to writing an ordinary **user program** for rtkernel: a tool or
application such as [sh](../userspace/tools/sh/sh.cc),
[dmesg](../userspace/tools/dmesg/dmesg.cc),
[marklinctl](../userspace/tools/marklinctl), or the
[tc](../userspace/tc) train-control UI. It covers the runtime a program
receives, the libraries it may use, how to declare it in the build, how to spawn
children, and how to run it.

A **user program** is an unprivileged EL0 task linked against the
[`_user_abi.cc`](../lib/user/_user_abi.cc) shim. It gets stdin/stdout/stderr
wired to a terminal via the name server, argv/env delivered over RPC, a heap,
and the full C++ runtime. This is the common case. If you are writing an early
boot server (an I/O server, the name server, the clock server) that comes up
*before* those services exist, you want a **system service** instead. See
[docs/writing-a-service.md](writing-a-service.md).

- [Overview](#overview)
- [Available libraries](#available-libraries)
- [The build factory](#the-build-factory)
- [Spawning child tasks](#spawning-child-tasks)
- [Worked example: `dmesg`](#worked-example-dmesg)
- [Running it](#running-it)
- [See also](#see-also)

---

## Overview

A user program is a task, and a task is an ELF image in the initrd that the
kernel loads into a fresh private address space and `eret`s into. Every
executable, service or program, shares the same startup path in
[`crt0.cc`](../lib/user/crt0.cc)'s `_start`: it runs C++ static constructors,
initializes the heap break, receives its arguments over a one-shot RPC handshake
from its parent, and then calls into the ABI shim's `__crt0_init_hook()` before
`main()`. The mechanics of that handshake, the linker script, and the crash
backtrace machinery are documented in
[docs/runtime-abi.md](runtime-abi.md); this doc assumes them.

What distinguishes an *ordinary program* is the ABI shim it links against.
Because a program is **not** marked `SYSTEM_COMPONENT`, the build gives it
[`_user_abi.cc`](../lib/user/_user_abi.cc), whose `__crt0_init_hook()`:

```cpp
void __crt0_init_hook() {
   // who_is() this program's stdio device via the name server, then open it
   user::services::who_is(user::internal::stdio_file_path_.c_str());
   stdout = fopen(user::internal::stdio_file_path_.c_str(), "rw");
   stdin  = stdout;
   stderr = stdout;
   varlog = fopen("/var/log", "rw");
   setvbuf(stdout, NULL, _IOLBF, 0);   // line-buffered terminal
   setvbuf(varlog, NULL, _IOLBF, 0);
   // ...
}
```

So by the time your `main()` runs you have:

- **`stdin`/`stdout`/`stderr`** all pointing at the same terminal `FILE*`
  (the device path was handed to you by your parent as `stdio="/dev/ttyS0"`),
  line-buffered. `printf`/`getchar`/etc. work.
- **argv/env** delivered over RPC, reachable through `user::thread::argc()` /
  `user::thread::argv(i)` and `getenv()` (see below).
- a **heap** (`malloc`/`new` work), backed by mimalloc.
- the **full C++ runtime**: STL, exceptions, RTTI, coroutines, crash backtraces.

### `main()` takes no arguments

There is no `argc`/`argv` on the stack. A normal loader would push them, but this
kernel has no loader that does. `crt0` declares and calls `main` with no
parameters ([`crt0.cc`](../lib/user/crt0.cc#L24)):

```cpp
extern void main();   // NOT int main(int, char**)
// ...
main();
exit(0);              // main() returning is equivalent to exit(0)
```

Your program therefore defines:

```cpp
void main() { /* ... */ }
```

Arguments are read through [`user/thread.h`](../lib/user/thread.h#L77) rather
than through parameters:

```cpp
auto             user::thread::argc();          // >= 1; argv(0) is the program's name
std::string_view user::thread::argv(int i);
std::string_view user::thread::current_name();  // == argv(0)
char*            getenv(const char* name);       // <cstdlib>, backed by the env map
```

Returning from `main()` (or calling [`user::thread::exit()`](../lib/user/thread.h#L130))
signals the parent and issues the `Exit()` syscall.

---

## Available libraries

This is the payoff of the runtime port work: a user program gets a genuinely
modern C++ environment on bare metal. The table summarizes what is available;
the port details (which upstream project, which patches) are in
[docs/runtime-abi.md](runtime-abi.md#library-ports).

| Facility | Available? | Notes |
| --- | --- | --- |
| C++ STL (libc++) | Yes | `<vector>`, `<string>`, `<unordered_map>`, `<algorithm>`, `<memory>`, `<string_view>`, etc. Used throughout the tools. |
| C++ exceptions + RTTI | Yes | `throw`/`catch`, `dynamic_cast`, `typeid`. Real DWARF unwinding via a baremetal libunwind. |
| C++ coroutines | Yes | `_LIBCPP_HAS_NO_COROUTINES` was patched back off; the train controller relies on them. |
| Crash stack traces | Yes | Demangled, per-frame backtrace on fault / uncaught exception / non-zero exit, resolved on-device. See [docs/runtime-abi.md](runtime-abi.md#crash-stack-traces). |
| `malloc`/`free`/`new`/`delete` | Yes | Transparently backed by mimalloc; the heap grows up into a lazily-committed region. |
| libc (C headers) | Partial | See the C-header list below. |
| C stdio (`fopen`, `printf`, `fgetc`, `fputc`, `fflush`, `putchar`, ...) | Yes | Reimplemented over the I/O server RPC. `fopen` accepts **only mode `"rw"`**. |
| `<filesystem>` / real files | **No** | `<filesystem>` is gutted; `realpath`/`getcwd`/`chdir` are stubbed. There is no VFS; a `FILE` is an RPC client to an I/O server. |
| Threads / `std::thread` / TLS / atomics-over-threads | **No** | A task is single-threaded. Use `Create` / `user::thread::create` to get another task (separate address space). |
| Locale / signals | **No** | Locale is a no-op; signals are typedef'd away. |
| Lua | Optional | Only if the program links `liblua` (via `EXTRA_LIBS`); `initd` uses it. |
| `libuser` (syscalls, RPC, services, print/log) | Yes | The glue layer; see below. |

### C headers

The libc is embeddedartistry's implementation under a newlib header overlay
([`lib/third-party/libc`](../lib/third-party/libc)). The headers that resolve
in a user program are:

```
assert.h  complex.h  ctype.h   dirent.h  endian.h  errno.h  float.h
inttypes.h  langinfo.h  limits.h  locale.h  math.h  memory.h  setjmp.h
stdarg.h  stdbool.h  stddef.h  stdint.h  stdio.h  stdlib.h  string.h
strings.h  time.h  unistd.h  wchar.h  wctype.h   (+ sys/, machine/, bits/)
```

The corresponding C++ wrappers (`<cstdio>`, `<cstring>`, `<cstdlib>`, ...) are
also present via libc++. Note that a header being *present* does not mean every
declaration is *backed*: filesystem/path calls in `unistd.h` are stubbed (for
example `realpath` always returns `NULL`, [`_c_compat.cc`](../lib/user/_c_compat.cc#L49)).

### `libuser` APIs

[`lib/user/`](../lib/user) is the userspace runtime and the primary API surface
you program against.

**Raw syscall wrappers** ([`user/syscalls.h`](../lib/user/syscalls.h)). You
rarely call these directly, since RPC and the service clients wrap them, but they
are the floor:

```cpp
namespace user::syscalls {
   int64_t Create(int priority, uint64_t entry) noexcept;
   tid_t   MyTid() noexcept;
   tid_t   MyParentTid() noexcept;
   void    Yield() noexcept;
   void    Exit() noexcept;   // [[noreturn]]
   int64_t Send(tid_t, void const* msg, size_t msglen, void* reply, size_t replylen) noexcept;
   int64_t Receive(tid_t*, void* msg, size_t msglen) noexcept;
   int64_t Reply(tid_t, void* reply, size_t replylen) noexcept;
   int64_t AwaitEvent(Event) noexcept;
}
```

**Service clients** ([`user/services.h`](../lib/user/services.h)). These are the
name-server / clock / I/O RPC clients most programs actually use:

```cpp
namespace user::services {
   // Name server
   void         register_as(std::string_view name, int channel = 0);
   rpc::client& who_is(const char* name);        // resolve a name to a server client
   bool         name_exists(const char* name);
   rpc::client& nameserver();

   // Terminal / character I/O (operate on a FILE*, e.g. stdin/stdout)
   int          putc(FILE*, char c);
   int          getc(FILE*, us_t timeout = 0_us);
   int          fflush(FILE*);

   // Clock server (/dev/rtc)
   tick_t       time();
   void         delay(tick_t ticks);
   void         delay_until(tick_t ticks);

   // "File" (I/O server) handles
   int          open(const char* pathname, int flags = 0, mode_t mode = 0);
   FILE*        fdopen(int fd, const char* mode);

   // Pseudo-terminals
   int          posix_openpt(int);
   std::string  ptsname(int fd);
}
```

`who_is()` returns a reference to a cached [`rpc::client`](../lib/user/rpc.h)
bound to a server's TID; you then `invoke<Method>(args...)` on it. The RPC
framework is described in
[docs/writing-a-service.md](writing-a-service.md) and
[docs/kernel.md](kernel/README.md#remote-procedure-calls-rpc).

**Task control** ([`user/thread.h`](../lib/user/thread.h)) covers argv/env access,
child spawning, and exit (see [Spawning child tasks](#spawning-child-tasks)).

**Output** ([`user/print.h`](../lib/user/print.h)) has two channels:

```cpp
int  user::print(const char* fmt, ...);   // -> stdout (the terminal)
     user::log (const char* fmt, ...);     // -> /var/log (read back by dmesg)
```

An ordinary program has both channels wired; a system service only has
`user::log`. Standard `printf` (to `stdout`) works too.

---

## The build factory

Every executable in the initrd is declared with **`add_user_program()`**
([`scripts/helpers.cmake`](../scripts/helpers.cmake#L15)). A program's
`build.cmake` is short. The real [dmesg](../userspace/tools/dmesg/build.cmake)
one, in full:

```cmake
add_user_program(
   bin/dmesg
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/dmesg.cc"
)
```

The arguments:

- **`target_path`** (first, positional) is the path *inside the initrd* where the
  binary lands, e.g. `bin/dmesg` or `sbin/clockd`. Slashes become the output
  directory under the sysroot; this is exactly the string you later pass to
  `init=` or to `initd.run{exec=...}`.
- **`FILES`** is the program's source files (the ABI shim is added for you).
- **`DEFINES`** is extra `target_compile_definitions`.
- **`EXTRA_LIBS`** is extra link libraries (e.g. `lua`); every program already
  links `user`, which drags in mimalloc / libc++ / libunwind / libc.
- **`SYSTEM_COMPONENT`** (flag). **Omit this for a user program.** Its presence
  selects [`_service_abi.cc`](../lib/user/_service_abi.cc) and defines
  `SYSTEM_COMPONENT`; its absence gives you
  [`_user_abi.cc`](../lib/user/_user_abi.cc) with terminal stdio. This one flag
  is the entire program-vs-service distinction at build time.

A multi-file example ([sh](../userspace/tools/sh/build.cmake)):

```cmake
add_user_program(
   bin/sh
   FILES
   "${CMAKE_CURRENT_LIST_DIR}/sh.cc"
   "${CMAKE_CURRENT_LIST_DIR}/fs.cc"
   "${CMAKE_CURRENT_LIST_DIR}/cmd.cc"
)
```

Under the hood the function compiles your sources plus the shim into an
executable, applies the shared linker script
[`lib/user/linker.ld`](../lib/user/linker.ld), links `user`, and registers the
target in a global list so `make_initrd.py` packs it into the ramdisk. Point the
build at your program's directory (its `build.cmake` needs to be reachable from
the userspace CMake tree; existing tools live under
[userspace/tools](../userspace/tools) and are pulled in from
[userspace/build.cmake](../userspace/build.cmake)).

---

## Spawning child tasks

A program creates other tasks entirely from userspace via
[`user/thread.h`](../lib/user/thread.h#L110). You do **not** call the `Create`
syscall directly. `user::thread::create()` looks the child's ELF up in the
initrd by name, issues `Create`, and then performs the argv/env RPC handshake:

```cpp
namespace user::thread {
   tid_t create(int priority, std::string_view thread_name);
   tid_t create(int priority, std::string_view thread_name, args& opts);
   void  wait_for(tid_t child);        // block until a direct child exits
   void  exit(int ec = 0) noexcept;    // [[noreturn]]
}
```

- **`thread_name`** is the child's initrd path, the same `target_path` string
  from `add_user_program` (e.g. `"bin/dmesg"`, `"sbin/clockd"`).
- **`priority`**: lower number = more urgent (0 is most urgent).

To pass arguments, an stdio device, or environment to the child, build an
[`args`](../lib/user/thread.h#L51) object:

```cpp
class args {
public:
   args();                                       // inherits the caller's env by default
   void set_stdio(std::string_view path);        // e.g. "/dev/ttyS0"
   void putarg(const char* value);               // append argv entry
   void putenv(const char* key, const char* value);
   void unputenv(const char* key);
   void clearenv();
};
```

For example, to spawn a shell on the primary terminal at priority 10:

```cpp
user::thread::args opts;
opts.set_stdio("/dev/ttyS0");
opts.putarg("bin/sh");                 // becomes the child's argv(0)
tid_t child = user::thread::create(/*priority=*/10, "bin/sh", opts);
user::thread::wait_for(child);
```

`create()` marshals `{stdio path, thread name, argv..., env...}` into a
[`ThreadInitArgsPacket`](../lib/user/thread.h#L12) and sends it to the freshly
created child, which receives it in `_start` before its `main()` runs
(see [`thread.cc`](../lib/user/thread.cc#L64)). Each child is an independent
task in its **own private address space**. This is process creation, not
threading; there is no shared memory beyond the read-only initrd.

> **Note (inference):** [`wait_for()`](../lib/user/thread.cc#L166) is marked
> `FIXME(kevin): This logic is helplessly broken` in the source. It currently
> just `listen_once()`s for one child-exit RPC, so treat "wait for a specific
> child" as best-effort.

---

## Worked example: `dmesg`

[dmesg](../userspace/tools/dmesg/dmesg.cc) is the smallest end-to-end tool: it
tails the kernel/`/var/log` stream to its terminal until the user hits `^C`.
Its entire registration is the three-line `build.cmake` shown
[above](#the-build-factory) (`bin/dmesg`, one source file, no
`SYSTEM_COMPONENT`).

Its `main()`, in full, shows the two things a program does: resolve a server by
name and RPC to it, and read/write its own terminal stdio.

```cpp
void main() {
   auto& client = user::services::who_is("/var/log");   // resolve the log I/O server
   uint64_t offset = 0;
   while (true) {
      // Pull one log record starting at `offset` via the I/O server's Read RPC
      auto pkt = client.invoke<rpc_wrapper::io::Read>(offset, 1, 0_us);
      if (pkt.size() == 0) {
         // Nothing new: poll stdin for a keypress (1us timeout)
         int c = user::services::getc(stdin, 1_us);
         if (c < 0) {
            user::services::delay(5_ticks);       // clock-server delay
         } else if (c == 0x3 /* ^C */) {
            user::thread::exit();
         }
      } else {
         offset      = *((uint64_t*)pkt.data());
         auto* text  = pkt.data() + 8;
         auto  len   = pkt.size() - 8;
         for (int i = 0; i < len; i++)
            std::putc(text[i], stdout);           // write to the terminal
         std::fflush(stdout);
         offset += len;
      }
   }
}
```

Things to notice, all grounded in the APIs above:

- **`who_is("/var/log")`** returns an `rpc::client&`; `client.invoke<Read>(...)`
  is a type-safe RPC that bottoms out on `Send`.
- **`user::services::getc(stdin, timeout)`** and **`std::putc(..., stdout)`**
  are the terminal. `stdin`/`stdout` were wired up by
  [`_user_abi.cc`](../lib/user/_user_abi.cc) before `main()`.
- **`user::services::delay(5_ticks)`** RPCs the clock server (`/dev/rtc`).
- **`user::thread::exit()`** ends the task and signals the parent.

---

## Running it

A program runs one of two ways.

**As the init binary.** The kernel creates exactly one first task, named by the
`init=` boot argument, baked into the image via `DEFAULT_BOOTARGS`
([README.md](../README.md#building-and-running-on-macos)):

```
DEFAULT_BOOTARGS = "init=sbin/initd logmask=7"     (default)
```

Set it at configure time to boot straight into your program instead of the
normal `initd`/Lua bring-up. For example, the CS452 milestone programs under
[userspace/assignments](../userspace/assignments) are selected this way:

```sh
cmake ... -DDEFAULT_BOOTARGS="init=bin/k1 logmask=7" . -B build
```

The `init=` value is the same initrd path you gave `add_user_program`. A program
booted directly as init has **no parent**, so it receives a faked `argv[0]` and
no terminal-service wiring beyond what it sets up itself
([`crt0.cc`](../lib/user/crt0.cc#L59)).

**Launched from `init.lua` / the shell.** This is the normal path. `initd` runs
[`userspace/services/init.lua`](../userspace/services/init.lua), whose
`initd.run{...}` binding calls `user::thread::create()` for you
([`initd/config.cc`](../userspace/services/initd/config.cc#L42)). To launch your
program at boot, add a line:

```lua
initd.run{prio=10, exec="bin/sh", args={}, stdio="/dev/ttyS0"}
```

where `exec` is the initrd path, `args` becomes argv, `env` (optional) is a table
of string KV pairs, and `stdio` is the terminal device the `_user_abi.cc` shim
will open. Interactively, the [sh](../userspace/tools/sh/sh.cc) shell resolves a
typed command to an initrd path and spawns it the same way.

---

## See also

- [docs/runtime-abi.md](runtime-abi.md): the per-program harness (`crt0`, the
  two ABI shims, stdio-over-RPC, the linker model, crash backtraces) and the
  third-party library ports (mimalloc, libc++, libunwind, libc, Lua).
- [docs/writing-a-service.md](writing-a-service.md): writing a system service:
  the `SYSTEM_COMPONENT` shim, the RPC server framework, and registering with the
  name server.
- [docs/kernel.md](kernel/README.md): kernel design (tasks, scheduling,
  IPC, events, virtual memory).
