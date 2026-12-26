# GMSpout

Live video between a GameMaker game and other programs on the same Windows PC, with [Spout 2](https://spout.zeal.co):
OBS, TouchDesigner, Resolume and other VJ software. Windows x64 only. For macOS there is **GMSyphon**, with the same
functions and the prefix `syphon_` instead of `spout_`.

- **Send** any surface each frame under a name of your choice: size, frame-rate limit and alpha handling are settings.
- **Receive** another program's picture into a surface, with its alpha.
- **List** what other programs are sending, and get events when sources, receivers and senders change.
- **On the GPU**: the picture never goes through main memory.
  The one exception is a program that runs on another graphics card: then the receiver copies it through the CPU, and
  `spout_receiver_is_gpu` returns false.
- Buffers work too, for pictures you make or read as bytes (these do go through the CPU).

## When to use it

**A good choice for:**

- Sending a clean game picture with transparency to programs that read Spout on the same Windows PC.
- Stage shows and art pieces that mix pictures from several programs without copies through main memory.

**Better with something else:**

- Normal streaming of a game: OBS can capture the game by itself, with no code and no extension.
- Any window or monitor whose program doesn't send Spout: use GMScreenCapture. On a Mac, use GMSyphon.
- Shows that can't risk surprises: test first, since we never tried it with OBS, Resolume or TouchDesigner themselves.

## Quick start

```gml
// Create
tx = spout_sender_create("My game", undefined);
spout_sender_set_alpha(tx, SpoutAlpha.Opaque);   // the application surface's alpha is leftovers of blending

// Post-Draw (or any event where the surface is finished)
spout_sender_send_surface(tx, application_surface);

// Clean Up
spout_sender_destroy(tx);
```

```gml
// Create: "" takes the first picture another program sends; or give an id of spout_get_sources()
surf = -1;
rx = spout_receiver_create("", function(_e)
{
    if (_e.kind == SpoutReceiverEventKind.Connected) show_debug_message("Connected to " + _e.name + " of " + _e.app);
});

// Draw: always keep what the function returns
surf = spout_receiver_receive_surface(rx, surf);
if (surface_exists(surf)) draw_surface(surf, 0, 0);

// Clean Up
spout_receiver_destroy(rx);
if (surface_exists(surf)) surface_free(surf);
```

In OBS, add a *Spout2 Capture* source (the obs-spout2-plugin) and pick the sender's name.

## Good to know

- Events arrive through the callbacks you pass, on the game's thread, on a later frame.
- Functions that do something return a `SpoutError`: 0 is Ok, failures are negative. `spout_last_error()` says it in words.
- A sender shows up in other programs with its **first frame**, not when it is created.
- A receiver can be made before its source exists. It waits, and connects again when the source comes back.
- `spout_receiver_receive_surface` makes the surface, and makes it again when the picture's size changes. While there is
  nothing new the surface keeps the last picture.
- A name that another sender has gets `_1` added: read it with `spout_sender_get_name` after the `Started` event.
- Spout does not tell a sender who is watching: `spout_sender_get_receiver_count` is always -1.
- Spout counts frames only if the Spout settings of that Windows user say so. GMSpout always counts for itself and does
  not touch those settings. For a sender that does not count, `spout_receiver_is_new_frame` is true on every call.
- Senders that share through memory instead of a texture (very old graphics cards) are not supported.
- The sender's surface can be `surface_rgba16float` with `spout_sender_set_format(tx, SpoutFormat.Rgba16Float)`.
- Alpha: `Keep` sends what is in the surface. VJ programs usually expect see-through pictures premultiplied: use
  `Premultiply` if edges look too bright. For an opaque game picture use `Opaque`.

The whole API, with comments: `source/GMSpout_gml/extensions/GMSpout/source/spec.gmidl`. The surface and buffer functions are in
the `GMSpout_Tools` script.

## Status (2026-12-11)

Windows x64, built with Visual Studio 2022 and tested on a Windows 10 PC with two graphics cards (Intel HD 630, which
the game uses, and NVIDIA GTX 1050), GameMaker runtime 2024.14.4.268. Autotest: **120 of 120 pass**.

| What | Verified by |
|---|---|
| Send and receive, pixel for pixel, with alpha and the right way up | a loopback in one game, and a separate program made only with the official Spout SDK, in both directions |
| Shared on the GPU | the same card in both programs; 100 sends of 1920x1080 take about 70 ms of the game's time |
| Receiving from a program on another graphics card (CPU copy) | the separate program on the NVIDIA card; pixels exact |
| Alpha modes, 8-bit and 16-bit float formats, scaling, odd sizes, buffers, frame-rate limit, reconnecting, events, every error code | the loopback |

Not verified:
- **OBS, TouchDesigner, Resolume or any other finished program**: none is installed on the test PC.
- A real HDR scene, and Windows 11.
- The reverse of the two-card case does not work, and is a limit of Spout: a program made with the stock SDK on another
  graphics card than the game's gets no picture from the game. Give both programs the same card in Windows' *Graphics
  settings*.

## The demo

`source/GMSpout_gml/GMSpout.yyp`: a menu, a page that sends an animated scene, a page that shows another program's picture, and
the autotest page. Put the extension in your game with the `GMSpout` extension, the `GMSpout_API` and `GMSpout_Tools` scripts and the
`ExtensionCore` extension with its scripts.

## Building

- `tools/windows/build.ps1` builds `GMSpout.dll` (Visual Studio 2022, CMake).
- `tools/windows/run.ps1 -Build -Ref` builds the demo and runs the autotest; `task.ps1` does it from SSH. `-Ref` runs
  `tools/ref/spout_ref.cpp` beside it, a program made only with the official Spout SDK (build it with `ref_build.ps1`).
- `tools/windows/shaders.ps1` compiles `vs_blit.hlsl` to `vs_blit.h`.
- The API glue is generated by extgen from `spec.gmidl`: `tools/extgen.sh`.

## Support

GMSpout is free, also in games that you sell (see the licence). If it helps your game, you can support Kaguva Games
on Ko-fi: https://ko-fi.com/kaguva. Tips pay for new extensions and test devices. They are never required.

## Licences

GMSpout: free to use, also in games you sell. Your game's credits must say "Uses GMSpout by Kaguva Games". See [LICENSE](LICENSE).

GMSpout contains parts of the Spout 2 SDK 2.007.018, Copyright (c) 2020 Lynn Jarvis, under the BSD 2-Clause licence
(`source/GMSpout_gml/extensions/GMSpout/source/third_party/spout/LICENSE.txt`). A game that ships it must include that notice.
