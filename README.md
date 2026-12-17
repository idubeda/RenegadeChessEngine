<div align = "center">
  <h1>Renegade</h1>
</div>

**Renegade is a free and open source chess engine. ♞**  

It is written in C++ from scratch, and values readability and simplicity. As the engine communicates through the UCI protocol, it can be connected to almost all chess user interfaces.  

The engine is fairly strong, and regularly competes in various tournaments organized by the engine testing community.  

## Features
### Board representation
- Uses bitboards to represent the location of the pieces on the board, which allows for fast and efficient operations
- Move generation relies on a number of precalculated tables, including plain magic bitboards for sliding pieces
- In addition to standard chess, it also supports the popular variants of FRC (Chess960) and DFRC

### Search
- The engine uses a fail-soft alpha-beta pruning framework with iterative deepening and principal variation search
- A large number of move ordering and pruning methods are implemented to make search more efficient (see `Search.cpp`)
- Supports multithreaded search and can utilize hundreds of threads on high-end workstations

### Evaluation
- Renegade makes use of modern NNUE (efficiently updatable neural network) technology for accurate position evaluation
- Its neural network was trained entirely on [self-play data](https://www.kaggle.com/datasets/pkrisz/renegade-chess-engine-training-data-viriformat), amounting to over 8.4 billion positions
- The network architecture is a `(768x14hm -> 1600)x2 -> 1x8` perspective net with input buckets and horizontal mirroring, featuring approximately 17.2 million parameters

## Usage

Renegade - like most chess engines - is a command line application implementing the UCI protocol. It should be used alongside a graphical user interface to be able to display the board and to enter moves more easily.

> [!NOTE]
> Precompiled executables for Windows and Linux can be found at [Releases](https://github.com/pkrisz99/Renegade/releases). These builds leverage modern x64 hardware instructions to maximize performance, if it fails to run, please try to [build it from source](https://github.com/pkrisz99/Renegade#compilation).

For advanced users, the engine can also be interacted with using the terminal. Most UCI commands are supported, including limiting search to a specific depth, time limit or node count.

The UCI `MultiPV` option selects 1–256 ranked variations (default 1). The C++ API
`Search::SearchMultiPVSinglethreaded(const Position&, const SearchParams&, const std::atomic<bool>* = nullptr)`
uses `SearchParams::multipv` (clamped to 1–256) and returns the last fully completed
depth as a score-descending `std::vector<Results>`, or an empty vector if no depth
completed. Each result starts with a distinct legal root move. This API searches on
one thread regardless of the configured UCI thread count; `SearchSinglethreaded`
remains a single-PV API. Node and time limits allow the first complete set to finish;
an explicit stop can interrupt it, in which case no set is returned.

Scores are scaled according to the estimated outcome of the game, an evaluation of 100 centipawns represents a 50% likelihood of winning.

If the engine doesn't receive the `uci` command, it defaults to pretty print outputs (if the compiler supports it):
```
Renegade chess engine 1.3.1 [Jul 14 2026 18:05:28]
position startpos
go depth 7
  1/ 1            20   0.00s    60knps  h= 0%  ->  +0.30  20-73-7   e2e4
  2/ 4            76   0.00s    67knps  h= 0%  ->  +0.40  24-71-6   e2e4 e7e5
  3/ 5           203   0.00s   104knps  h= 0%  ->  +0.21  18-74-9   e2e4 c7c5 g1f3
  4/ 6           418   0.00s   154knps  h= 0%  ->  +0.40  24-71-6   e2e4 c7c5 g1f3 g8f6
  5/ 9         1,098   0.00s   274knps  h= 0%  ->  +0.25  19-73-8   e2e4 c7c5 g1f3 b8c6 c2c3
  6/ 8         1,463   0.00s   313knps  h= 0%  ->  +0.27  19-73-8   e2e4 c7c5 g1f3 b8c6 c2c3 +3
  7/13         3,288   0.01s   480knps  h= 0%  ->  +0.23  18-74-8   e2e4 e7e5 g1f3 b8c6 d2d4 +4
bestmove e2e4
```

Some useful custom commands are also implemented, such as `eval`, `draw` and `fen`.

## Compilation

If you would like to compile Renegade for yourself, run the following commands:

```bash
git clone https://github.com/pkrisz99/Renegade.git --depth 1
cd Renegade/Renegade
make
```

The recommended compiler is Clang 22, though older versions should work as long as they support C++20.

> [!NOTE]
> By default this will download the latest development version, rather than the most recent release. It generally should be stable, but there are no guarantees, please report any bugs that you encounter. 

### Android shared library

The Android NDK Clang toolchain can build an ARM64 shared library:

```bash
cd Renegade
make build=android-library CXX=/path/to/android-ndk/toolchains/llvm/prebuilt/<host>/bin/clang++
```

The output is `obj/android/libRenegadeBridge.so` for Android API 25 and newer. The Unity bridge is in `unity/RenegadeBridge.h`.

The bridge retains one engine position and exposes the existing Unity C# interface: UCI moves, FEN, evaluation and blocking search. Run search off the Unity main thread. `renegade_stop_search` may be called from another thread; other bridge calls wait for a running search. Chess960 FEN castling rights must use rook-file letters (Shredder-FEN), not `KQkq`. The bridge's game-state query uses the engine's search-oriented draw rules; the Unity game remains responsible for game rules and draw claims.

The bridge also exposes independent standard-chess `renegade_context` instances. Each owns its position, search state and 1–256 MiB hash table; different contexts and the legacy engine can search concurrently. Creation and hash resizing return explicit status codes; `renegade_init_with_hash_mb` initializes the legacy engine with a specified 1–256 MiB hash without first allocating the default, and `renegade_try_set_hash_mb` resizes it. An already initialized legacy engine is unchanged by initialization. Failed resizing preserves the previous table, but successful resizing briefly holds both tables. These controls cover hash allocation (and the context object's allocation), not every engine allocation or operating-system memory-pressure termination. No automatic fallback size is selected.

Call `renegade_context_prepare` before dispatching a blocking `renegade_context_analyse`; `renegade_context_stop` cancels even before the worker starts. Join all calls and prevent new calls before destroying a context. A stopped prepared context can be destroyed once no worker can enter it. Other operations return busy while it is prepared or searching. Contexts support standard chess only: creation fails while legacy Chess960 is enabled, and `renegade_try_set_chess960` rejects enabling it while any context exists. The legacy void setter logs such failures.

`renegade_search_with_nodes` also accepts 64-bit hard (`nodes`) and soft (`softnodes`) node limits. Zero disables a limit; at least one search limit is required. The hard limit is checked during search, while the soft limit is checked after each completed depth. The first depth completes even when it exceeds a node limit; the limits can be combined with depth and movetime.

`renegade_search_with_analysis` accepts the same limits and returns the final completed principal variation as space-separated UCI moves plus win/draw/loss model estimates per 1000 from the root side to move. It returns an error if an output buffer is too small.

`renegade_analyse` accepts the same limits and a MultiPV count from 1 to 256. It returns ranked lines from the last fully completed depth, capped by the number of legal root moves. Each line includes score, depth, and WDL estimates; its UCI moves are returned as a newline-separated list of space-separated PVs. The caller supplies space for the requested number of metadata records and a text buffer. It returns the line count, or -1 for invalid inputs, no legal moves, an insufficient buffer, or search failure. Search leaves the position unchanged and follows the same blocking and threading rules as the other bridge searches.

The bridge has no calibrated Elo or playing-strength levels. Device testing and Unity Android packaging are still required.

## Acknowledgments
Getting this far would not have been possible without the members of the [Stockfish](https://github.com/official-stockfish/Stockfish) and [Engine Programming Discord](https://github.com/EngineProgramming/engine-list), and the decades of prior research done into chess programming.  

In particular, Renegade makes use of many ideas from [Akimbo](https://github.com/jw1912/akimbo), [Ethereal](https://github.com/AndyGrant/Ethereal), [Motor](https://github.com/martinnovaak/motor), [PlentyChess](https://github.com/Yoshie2000/PlentyChess), [Reckless](https://github.com/codedeliveryservice/Reckless), [Stockfish](https://github.com/official-stockfish/Stockfish), [Stormphrax](https://github.com/Ciekce/Stormphrax) and [Viridithas](https://github.com/cosmobobak/viridithas). These are all fantastic engines, and you are highly encouraged to check them out!  

The neural networks were trained with [bullet](https://github.com/jw1912/bullet), and win-draw-loss models have been calculated using [Stockfish's WDL fitting tool](https://github.com/official-stockfish/WDL_model). Testing changes requires playing a large number of games, and this is being managed using the [OpenBench](https://github.com/AndyGrant/OpenBench) testing framework.  

Additionally, I would also like to thank everyone who helped out, gave feedback, tested the engine, or has otherwise shown interest in this project!