# Burnout Paradise Decompilation

[Project website](https://decomp.adriwin.fr/) · [Xbox 360 source](https://github.com/BurnoutDecomp/b5-decomp/tree/x360/src) · [ByteMatch](https://bytematch.dev/BurnoutDecomp/b5-decomp) · [Where to play](#where-to-play) · [Roadmap](#roadmap)

Rebuilding **Burnout Paradise** in C++ and byte-matching **Artist Breaker**, a January 2008 Xbox 360 development build.

The original Xbox 360 compiler turns the recovered source into PowerPC instructions. The matching tools compare those instructions with the game's executable, one function at a time.

## Xbox 360 progress

| Artist Breaker | Latest published results |
| --- | --- |
| Code | [![Code matched on ByteMatch](https://bytematch.dev/BurnoutDecomp/b5-decomp.svg?mode=shield&label=Code&measure=matched_code_percent)](https://bytematch.dev/BurnoutDecomp/b5-decomp) [![Matched bytes](https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Fdecomp.adriwin.fr%2Fapi%2Fbytematch%2Fsummary&query=%24.totals.all.matched_bytes&label=Matched%20bytes&color=087f8c)](https://decomp.adriwin.fr/#bytematch) [![Catalogued bytes](https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Fdecomp.adriwin.fr%2Fapi%2Fbytematch%2Fsummary&query=%24.totals.all.bytes&label=Catalogued%20bytes&color=53657d)](https://decomp.adriwin.fr/#bytematch) |
| Functions | [![Matched functions](https://bytematch.dev/BurnoutDecomp/b5-decomp.svg?mode=shield&label=Functions&measure=matched_functions)](https://bytematch.dev/BurnoutDecomp/b5-decomp) |
| Compilation | [![Compiled native sources](https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Fdecomp.adriwin.fr%2Fapi%2Fbytematch%2Fsummary&query=%24.totals.objects.compiled&label=Sources%20compiled&color=087f8c)](https://decomp.adriwin.fr/#verification) [![Native sources](https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Fdecomp.adriwin.fr%2Fapi%2Fbytematch%2Fsummary&query=%24.totals.objects.sources&label=Native%20sources&color=53657d)](https://decomp.adriwin.fr/#bytematch) |

The [interactive map](https://decomp.adriwin.fr/#bytematchExplorer) lets you drill down from the whole game to a single function. The [dashboard](https://decomp.adriwin.fr/#bytematch) also shows how much code matches from reconstructed C++ alone. The overall figures include verified Xbox SDK code.

The [native Xbox 360 executable](https://github.com/BurnoutDecomp/BP-Decomp_Workflow/blob/main/progress/bytematch-link.json) has linked successfully and passed static verification. Compiling a file, matching its instructions and playing the game are three different milestones.

## Where to play

**[Download the archived PC builds](https://decomp.adriwin.fr/?archive=true#archive)** · [Controller setup](docs/CONTROLLERS.md)

The PC builds have been playable for so long that the entire port is already in the archive. It's in the garage waiting for its replacement.

<!-- Original template: https://imgflip.com/memetemplate/Always-Has-Been -->
<p align="center">
  <img src=".github/images/always-has-been.png" width="640" alt="Two astronauts looking at Earth. “Wait, there's a playable PC build?” / “Always has been”">
</p>

Choose **Full game** for a first install. **Update only** needs the existing game assets. The [`dev` branch](https://github.com/BurnoutDecomp/b5-decomp/tree/dev) preserves this legacy port. Current reconstruction work lives on [`x360`](https://github.com/BurnoutDecomp/b5-decomp/tree/x360).

## Under the hood

Take one crash. The game has to [stream the street into memory](https://github.com/BurnoutDecomp/b5-decomp/blob/x360/src/GameSource/World/BrnWorldGraphicsStreamer.cpp), [simulate the car](https://github.com/BurnoutDecomp/b5-decomp/tree/x360/src/GameSource/Physics/VehicleManager) and [deform the bodywork](https://github.com/BurnoutDecomp/b5-decomp/tree/x360/src/GameSource/Physics/DeformationManager). Reconstructing those systems requires the exact layout of the data they share.

PS3 debug symbols can reveal what the developers called a field. Xbox 360 instructions show where the field sits in memory and how the game uses it. AI coding agents trace these connections and investigate differences. The [verification tools](https://github.com/BurnoutDecomp/BP-Decomp_Workflow#object-comparison) check the compiled result.

Sometimes a mismatch leads back to the tools themselves. The game's advertising library came from an older compiler. [Changing the compiler for that library](https://github.com/BurnoutDecomp/b5-decomp/commit/8c3b4e096c18b2c630fb728ae7ddffb9ccbc684e) recovered dozens of exact matches without changing its source.

## Roadmap

The [project roadmap](https://decomp.adriwin.fr/#roadmap) tracks each build. The temporary x64 port will use the archive as a reference. The definitive port will use the reconstructed PC architecture of *The Ultimate Box*.

| Phase | Goal |
| --- | --- |
| **01 · Original Engine Reconstruction** (active) | Match Artist Breaker on Xbox 360. Build a temporary x64 port from scratch, then match the Internal and External Breaker builds. |
| **02 · Cross-Platform Reconstruction** | Match version 1.6 on Xbox 360 and PS3, plus *The Ultimate Box* on PC. |
| **03 · Definitive PC Port & Engine Modernization** | Bring Breaker to the recovered *Ultimate Box* architecture. Preserve the original behavior while modernizing rendering and improving performance, with Linux and macOS support planned. |
| **04 · DLCs & Post-Release Features** | Match version 1.9 on Xbox 360 or PS3 and bring later features and DLC support to the definitive port. |
| **05 · Historical Preservation** | Recover the Xbox 360 prototypes from 13 November 2006 and 22 February 2007, plus the PS3 build from 31 August 2007. Document how the game changed. |
| **06 · Paradise Recombined** | Bring selected driving mechanics, events and systems from the prototypes together in one playable edition on the modernized PC engine. |

To contribute, start with the [native workflow](https://github.com/BurnoutDecomp/BP-Decomp_Workflow#native-setup). Report [source issues](https://github.com/BurnoutDecomp/b5-decomp/issues) or [tooling issues](https://github.com/BurnoutDecomp/BP-Decomp_Workflow/issues) with the branch, commit and evidence needed to reproduce the problem.
