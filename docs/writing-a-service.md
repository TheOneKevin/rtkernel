# Writing a system service

A **service** is a long-running EL0 task that exposes RPC endpoints to other
tasks: the clock server, the UART I/O servers, the name server, the pseudo-tty
daemon, the Märklin controller. Some come up at boot before there is a terminal
or even a name server to ask, and are marked `SYSTEM_COMPONENT`. This document
covers how to write one, grounded in the code that already exists.

- [Overview](#overview)
- [The RPC framework](#the-rpc-framework)
  - [`rpc::server`: the receiving side](#rpcserver-the-receiving-side)
  - [`rpc::client`: the calling side](#rpcclient-the-calling-side)
  - [Serialization: `MessageStream` and `MessageBuffer`](#serialization-messagestream-and-messagebuffer)
  - [Deferred replies](#deferred-replies)
- [The name server](#the-name-server)
- [Anatomy of a service](#anatomy-of-a-service)
- [Worked example: the clock server](#worked-example-the-clock-server)
- [Registering and launching a service](#registering-and-launching-a-service)
- [Cross-references](#cross-references)

---

## Overview

An ordinary program (`sh`, `dmesg`, `tc`) is spawned on demand, has a controlling
terminal, and mostly *calls* services. A service is the other half: it is
created once at boot, never returns from its main loop, and *answers* RPC
requests from everyone else. Mechanically the two are the same kind of EL0 task,
built by the same [`add_user_program()`](../scripts/helpers.cmake) factory. The
difference is which **ABI shim** is compiled in and whether the task sits in a
`Receive`/`Reply` loop.

**`SYSTEM_COMPONENT` services have no terminal.** The early boot servers (the
I/O servers, name server, clock server) come up *before* there is a name server
to resolve or a terminal to open, so they cannot depend on the machinery an
ordinary program takes for granted. Marking a program `SYSTEM_COMPONENT` selects
the [`_service_abi.cc`](../lib/user/_service_abi.cc) shim, which leaves
`stdin`/`stdout`/`stderr` **null**. The consequence: a service cannot `printf`
to a screen, because `user::print()` goes nowhere. Its only diagnostic channel is
`user::log()`, routed to the kernel log at `/var/log` and read back by the
[`dmesg`](../userspace/tools/dmesg/dmesg.cc) tool (see
[stdio is RPC](runtime-abi.md#stdio-is-rpc) and
[the two ABI shims](runtime-abi.md#the-two-abi-shims) in the runtime doc).

Throughout this doc, "the clock server" refers to
[`userspace/services/rtc/main.cc`](../userspace/services/rtc/main.cc), which is
built as the program `sbin/clockd`.

---

## The RPC framework

Raw [SRR IPC](kernel/README.md#inter-process-communication-ipc) (`Send`/`Receive`/
`Reply`) is the only way tasks exchange data, but hand-packing byte buffers is
tedious and error-prone. Userspace layers a **type-safe RPC framework** over it
([`lib/user/rpc.h`](../lib/user/rpc.h),
[`lib/user/private/rpc_impl.h`](../lib/user/private/rpc_impl.h),
[`rpc_pack.h`](../lib/user/private/rpc_pack.h),
[`rpc_traits.h`](../lib/user/private/rpc_traits.h)).

The central idea: **a server "method" is just an ordinary free function.** You
declare a function signature, register the function pointer with the server, and
the framework uses template `function_traits`
([`rpc_traits.h`](../lib/user/private/rpc_traits.h)) to derive how to serialize
its arguments, deserialize them on the far side, invoke it, and marshal the
return value back. The client calls the *same* function pointer and gets the
declared return type back, transparently.

### `rpc::server`: the receiving side

The server is a **global singleton** ([`rpc::server()`](../lib/user/rpc.h#L62)),
so every part of a task shares one dispatch table. Stripped to the interface a
service author touches ([`rpc_impl.h`](../lib/user/private/rpc_impl.h#L191)):

```cpp
class user::internal::_server_impl {
public:
   // Register a handler. `Function` is a function pointer used both as the
   // implementation and (via its name) as the dispatch key.
   template <auto Function> void add_handler();

   // Register a handler whose reply is deferred: the request is decoded and
   // `Deferred` is invoked, but no Reply() is sent; the service replies later
   // via rpc::defer_reply<Function>(...). `Function` gives the wire signature;
   // `Deferred` must have the same arguments and return void.
   template <auto Function, auto Deferred> void add_deferred();

   // Block in Receive(), decode one request, dispatch it, (usually) Reply().
   void listen_once();

   // TID of the request currently being serviced (INVALID if none).
   tid_t sender_tid() const;
};

user::internal::_server_impl& user::rpc::server();   // the singleton accessor
```

**Dispatch is keyed on the function's name, not a raw pointer.** When you
`add_handler<Foo>()`, the framework computes a compile-time hash of the
fully-qualified name of `Foo` (via the `type_name<_ns<Function>>()` trick in
[`add()`](../lib/user/private/rpc_impl.h#L358)) and stores the handler in an
`unordered_map<size_t, ...>`. The client packs that same hash as the first 8
bytes of every message. [`listen_once()`](../lib/user/private/rpc_impl.h#L215)
reads it back, looks up the handler, and calls a `_handler_wrapper<Fn>` that
unpacks the arguments from the stream and invokes `Fn`. So "dispatch by function
identity" is realized as a name-hash lookup. Two functions with the same name in
different namespaces are distinguished because the hash covers the full
qualified name.

A handler that throws is caught inside `listen_once()`; the exception is logged
and an error packet is sent back so the waiting client does not hang
([`rpc_impl.h`](../lib/user/private/rpc_impl.h#L241)).

### `rpc::client`: the calling side

A [`client`](../lib/user/private/rpc_impl.h#L58) wraps one server's TID. Calling
`invoke<Fn>(args...)` performs the underlying `Send` and returns `Fn`'s declared
return type:

```cpp
class user::rpc::client {
public:
   client(tid_t tid);
   void  set_tid(tid_t tid);
   tid_t get_tid() const;

   // Serialize the function hash + args, Send() to the server, block for the
   // reply, and return the deserialized result (Fn's declared return type).
   template <auto Function, typename... Args>
   decltype(auto) invoke(Args&&... args);

   void silence_all_logs();
};
```

At the call site the framework `static_assert`s that the argument count and
types match `Fn`'s signature, and that neither the arguments nor the return type
are dynamically sized ([`rpc_impl.h`](../lib/user/private/rpc_impl.h#L85)). The
client keeps its send/reply staging buffers as members and reuses them across
calls, so the hot path does not allocate. (This buffer caching was an explicit
optimization: commit `2ca9f33`, "Improve RPC performance by caching the message
buffers".)

### Serialization: `MessageStream` and `MessageBuffer`

Arguments are packed by [`rpc_pack.h`](../lib/user/private/rpc_pack.h). Any
**trivially-copyable** type is packed by `memcpy` into a `MessageStream`
([`pack`/`unpack`](../lib/user/private/rpc_pack.h#L228)), and its size must be
known at compile time (`pack_size<T>()`). That is why RPC argument and return
types are small POD structs like [`rpc_wrapper::ns::Task`](../userspace/services/include/rpc_wrapper/interface.h#L33)
and [`TaskName`](../userspace/services/include/rpc_wrapper/interface.h#L13),
not `std::string` or `std::vector`.

For payloads larger than a scalar there is
[`MessageBuffer<N>`](../lib/user/private/rpc_pack.h#L109): a fixed-capacity
buffer with a small metadata header (a `hash`/`error` union, a `size`, and a
`channel`). If a handler takes a `MessageBuffer<N>` as its first argument, or
returns one, the framework moves the buffer instead of copying element-by-element.
This is how the I/O servers ship UART data with near-zero copies (commit
`6792b7d`, "RPC work to support zero-cost large buffers"). The I/O `RxPacket` /
`TxPacket` types are aliases of `MessageBuffer<N>`
([`interface.h`](../userspace/services/include/rpc_wrapper/interface.h#L24)).

### Deferred replies

Normally `listen_once()` calls the handler and immediately `Reply()`s with its
return value. But a server often cannot answer right away. A `Delay` request
must not be answered until N ticks have elapsed; a `WhoIs` for a service that
has not registered yet must wait. **Deferred replies** decouple the two: the
handler records the sender's TID and returns *without* replying, unblocking the
server to accept more requests. Later, some other event triggers the actual
`Reply`.

```cpp
namespace user::rpc {
   // Reply to a void-returning handler `Function`.
   template <auto Function>
   auto defer_reply(tid_t tid);

   // Reply to a non-void handler `Function` with `result`
   // (checked against Function's declared return type).
   template <auto Function, typename T>
   auto defer_reply(tid_t tid, T&& result);

   // Escape hatch: reply with an arbitrary T, unchecked against any signature.
   template <typename T>
   auto defer_reply_unsafe(tid_t tid, T&& result);
}
```

A deferred endpoint is registered with `add_deferred<Function, Deferred>()`. The
sender still blocks in its `Send()` (that is SRR); it is the *server* that is
freed to keep working. This is the notifier/server driver pattern: a low-priority
**notifier** task loops on `AwaitEvent()` and pokes the server on each hardware
event, and the server uses `sender_tid()` inside the deferred handler to remember
who to wake, then `defer_reply<Fn>(tid, ...)` when the condition is met. The
[worked example](#worked-example-the-clock-server) below shows both halves.

---

## The name server

Services need to find each other without hard-coding TIDs. The **name server**
is the `initd` task itself, and it lives at the well-known **TID 0**. The client
side simply constructs `rpc::client{tid_t{0}}`
([`services.cc`](../lib/user/services.cc#L187)), so no bootstrap lookup is
needed. Its handlers are installed in
[`initd/main.cc`](../userspace/services/initd/main.cc#L69) and implemented in
[`initd/ns.cc`](../userspace/services/initd/ns.cc).

The wire protocol ([`interface.h`](../userspace/services/include/rpc_wrapper/interface.h#L32)):

```cpp
struct TaskName {                       // names are fixed-size for POD packing
   static constexpr size_t MaxNameLength = 31;
   char name[MaxNameLength + 1];
};

namespace rpc_wrapper::ns {
   struct Task {
      tid_t id      = tid_t::INVALID;
      int   channel = -1;
      constexpr bool valid() const;      // id set && channel >= 0
   };

   int  RegisterAs(TaskName, int channel);  // publish (caller's TID, channel) under name
   Task WhoIs(TaskName);                     // resolve name -> Task; BLOCKS until registered
   Task TryGetName(TaskName);                // non-blocking probe; invalid Task if absent
}
```

A registration stores a `(tid, channel)` pair keyed by name, where `channel`
lets one server multiplex several named endpoints (the I/O and pty servers use
it). The interesting case is **`WhoIs` for a name that has not been registered
yet**. Rather than fail, the name server parks the caller. `Defer_WhoIs`
([`ns.cc`](../userspace/services/initd/ns.cc#L63)) pushes the caller's TID onto a
`blocked_tasks` list; when the service finally calls `RegisterAs`,
`local_register_as` walks that list and `defer_reply<WhoIs>(id, service)`s each
waiter. This lets a client `WhoIs` a service before it has booted and simply
block until it exists (commit `3df218f`, "Added ability to defer WhoIs() call
until the service is registered"). `WhoIs` is therefore registered with
`add_deferred<WhoIs, Defer_WhoIs>()`, while `RegisterAs`/`TryGetName` are plain
`add_handler`s.

Service authors rarely touch the wire types directly. The convenience wrappers
in [`user/services.h`](../lib/user/services.h) do the `TaskName` marshalling and
cache resolved clients ([`services.cc`](../lib/user/services.cc#L94)):

```cpp
namespace user::services {
   void         register_as(std::string_view name, int channel = 0);
   rpc::client& who_is(const char* name);          // blocks until name exists
   task_desc    who_is_channel(const char* name);  // returns (channel, tid)
   bool         name_exists(const char* name);      // TryGetName, non-blocking
   rpc::client& nameserver();                        // the TID-0 client
}
```

---

## Anatomy of a service

Every service shares the same skeleton:

1. **The `_service_abi.cc` shim.** Selected automatically by `SYSTEM_COMPONENT`
   ([`helpers.cmake`](../scripts/helpers.cmake#L24)). Its `__crt0_init_hook`
   nulls the standard streams and opens only `/var/log`
   ([`_service_abi.cc`](../lib/user/_service_abi.cc)). There is no `main()`
   argument vector on the stack; `argv`/`env` arrive over RPC in `_start`
   before `main()` runs (see [Entry: crt0](runtime-abi.md#entry-crt0)). A
   service reads them with `thread::argc()` / `thread::argv(i)`.

2. **Handler functions.** Free functions whose signatures *are* the RPC
   contract. Their bodies may call `rpc::server().sender_tid()` to learn who is
   asking.

3. **The main loop.** Construct nothing special, since the server is the global
   singleton. Register handlers, publish a name, then loop forever:

   ```cpp
   void main() {
      rpc::server().add_handler<Foo>();
      rpc::server().add_deferred<Bar, Deferred_Bar>();
      services::register_as("/dev/foo");
      while (true) rpc::server().listen_once();
   }
   ```

There is no `stdin`/`stdout` involved anywhere; all input and output is RPC and
`AwaitEvent`.

---

## Worked example: the clock server

[`rtc/main.cc`](../userspace/services/rtc/main.cc) (built as `sbin/clockd`) is
the smallest complete service that exercises every pattern: plain handlers,
deferred handlers, the notifier/server split, and name registration. It exposes
three endpoints ([`interface.h`](../userspace/services/include/rpc_wrapper/interface.h#L53)):

```cpp
namespace rpc_wrapper::clock {
   tick_t Time();               // current time in ticks since first UPDATE_TIME
   int    Delay(tick_t ticks);  // block the caller for `ticks`
   int    DelayUntil(tick_t);   // block the caller until absolute tick count
}
```

**Two roles, one binary.** `main()` inspects `thread::argc()` to decide whether
it is the *server* or its *notifier*
([`rtc/main.cc`](../userspace/services/rtc/main.cc#L97)). The server is spawned
with one argument (the notifier priority); it then `thread::create()`s a copy of
itself with no arguments, which becomes the notifier.

**The server loop** registers `Time` as a plain handler, and `Delay`/`DelayUntil`
as *deferred* handlers, then registers its name and listens
([`rtc/main.cc`](../userspace/services/rtc/main.cc#L73)):

```cpp
rpc::server().add_handler<Time>();
rpc::server().add_deferred<Delay, Deferred_Delay>();
rpc::server().add_deferred<DelayUntil, Deferred_DelayUntil>();
rpc::server().add_handler<UpdateTime>();     // called by the notifier
services::register_as("/dev/rtc");
while (true) rpc::server().listen_once();
```

`Deferred_Delay` does *not* reply. It records the sender and a wake-up time on a
queue and returns, freeing the server ([`rtc/main.cc`](../userspace/services/rtc/main.cc#L32)):

```cpp
static void Deferred_Delay(tick_t ticks) {
   auto task = new TasksToDelay{
      .id          = rpc::server().sender_tid(),
      .wakeup_time = cur_time_us + us_t(ticks),
   };
   task_queue.push_back(task);
}
```

**The notifier** blocks on the `UPDATE_TIME` event (the 10 ms tick). On each one,
it invokes the `UpdateTime` endpoint back on its parent, the server
([`rtc/main.cc`](../userspace/services/rtc/main.cc#L88)):

```cpp
static void notifier_main() {
   rpc::client client{user::thread::get_parent_tid()};
   while (true) {
      uint64_t new_time = user::syscalls::AwaitEvent(Event::UPDATE_TIME);
      client.invoke<UpdateTime>(us_t{new_time});
   }
}
```

`UpdateTime` (a normal handler) advances the clock and walks the delay queue,
issuing the deferred replies that finally unblock the sleepers
([`rtc/main.cc`](../userspace/services/rtc/main.cc#L48)):

```cpp
if (task->wakeup_time <= cur_time_us) {
   rpc::defer_reply_unsafe<int>(task->id, (int)cur_time_us);  // wakes the sleeper
   task_queue.remove(task);
   delete task;
}
```

Note it uses `defer_reply_unsafe<int>` rather than `defer_reply<Delay>`. Both
`Delay` and `DelayUntil` sleepers share one queue and the reply type (`int`) is
what matters here, so the unchecked variant sidesteps naming a single signature.

**The client side** is trivial by comparison. `user::services::delay()` just
resolves the server by name and calls the endpoint
([`services.cc`](../lib/user/services.cc#L161)):

```cpp
tick_t user::services::time() {
   auto& clock_server = who_is("/dev/rtc");
   return clock_server.invoke<rpc_wrapper::clock::Time>();
}
```

From the caller's point of view `invoke<Time>()` is an ordinary function call
that returns a `tick_t`. The `Send`, the block, the deferred wake-up, and the
reply are all hidden.

---

## Registering and launching a service

**Build.** Add the program with the shared factory
[`add_user_program()`](../scripts/helpers.cmake#L13), marking it
`SYSTEM_COMPONENT` so it gets the service ABI shim
([`rtc/build.cmake`](../userspace/services/rtc/build.cmake)):

```cmake
add_user_program(
   sbin/clockd
   FILES "${CMAKE_CURRENT_LIST_DIR}/main.cc"
   SYSTEM_COMPONENT
)
```

The factory's arguments:

| Argument | Meaning |
| --- | --- |
| `target_path` | Install path inside the initrd, e.g. `sbin/clockd`; `/` is flattened into the target name |
| `FILES` | Source files (the ABI shim is appended automatically) |
| `SYSTEM_COMPONENT` | Flag: compile in [`_service_abi.cc`](../lib/user/_service_abi.cc) and define `SYSTEM_COMPONENT`; omit it and a normal program gets [`_user_abi.cc`](../lib/user/_user_abi.cc) |
| `SERVICE_ABI` | Override the ABI shim with a custom file (initd does this for its own bootstrap) |
| `DEFINES` | Extra `target_compile_definitions` |
| `EXTRA_LIBS` | Extra link libraries beyond `user` (e.g. `lua`) |

Include the program's `build.cmake` from
[`userspace/services/build.cmake`](../userspace/services/build.cmake) so it joins
the initrd.

**Launch.** `initd` reads [`userspace/services/init.lua`](../userspace/services/init.lua)
at boot and spawns each service through the `initd.run{...}` Lua binding, which
lands in `l_run` → `thread::create()`
([`initd/config.cc`](../userspace/services/initd/config.cc#L42)). The clock
server line passes its notifier priority as an argument:

```lua
initd.run{prio=1, exec="sbin/clockd", args={ "3" }}
```

`initd.run` accepts `prio`, `exec`, optional `args` (string array → `argv`),
optional `env` (string map), and optional `stdio` (a device path, used only by
ordinary programs like the shell). I/O servers have their own binding,
`initd.spawn_io_server{...}`. Because the topology lives in Lua, adding or
reordering services needs no recompile of `initd`.

---

## Cross-references

- [docs/runtime-abi.md](runtime-abi.md): the per-program runtime harness. The
  `_service_abi` vs `_user_abi` shims, how `argv`/`env` arrive over RPC, the
  fully-static/fixed-address linking model, and why a system component logs to
  `/var/log` instead of a terminal.
- [Inter-process communication (IPC)](kernel/README.md#inter-process-communication-ipc)
  in the kernel design doc: the Send/Receive/Reply rendezvous primitives that
  the RPC framework is built on.
- [Remote procedure calls (RPC)](kernel/README.md#remote-procedure-calls-rpc):
  the high-level summary this document expands on.
