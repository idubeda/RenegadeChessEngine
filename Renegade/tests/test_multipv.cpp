#include "../Search.h"
#include "../Neural.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <set>
#include <thread>

void GenerateMagicTables();

static void CheckLines(const Position& root, const std::vector<Results>& lines, int count, int depth) {
	assert(static_cast<int>(lines.size()) == count);
	std::set<std::string> moves;
	for (size_t i = 0; i < lines.size(); ++i) {
		const Results& result = lines[i];
		assert(result.depth == depth && !result.pv.empty());
		if (i) assert(lines[i - 1].score >= result.score);
		assert(moves.insert(result.BestMove().ToString(true)).second);
		Position position = root;
		for (const Move& move : result.pv) {
			MoveList legal{};
			position.GenerateAllLegalMoves(legal);
			bool found = false;
			for (const ScoredMove& candidate : legal) found |= candidate.move == move;
			assert(found);
			position.PushMove(move);
		}
	}
}

int main() {
	GenerateMagicTables();
	LoadDefaultNetwork();
	Search search;
	search.TranspositionTable.SetSize(16, 1);
	SearchParams params{};
	params.depth = 3;
	params.multipv = 4;
	Position root;
	auto lines = search.SearchMultiPVSinglethreaded(root, params);
	CheckLines(root, lines, 4, 3);
	TranspositionEntry entry{};
	assert(!search.TranspositionTable.Probe(root.Hash(), entry, 0));

	search.TranspositionTable.Store(root.Hash(), 60, 123, ScoreType::Exact, 0, lines[0].BestMove(), 0, true);
	const Move storedMove = lines[0].BestMove();
	search.SearchMultiPVSinglethreaded(root, params);
	assert(search.TranspositionTable.Probe(root.Hash(), entry, 0));
	assert(entry.depth == 60 && entry.score == 123 && Move(entry.packedMove) == storedMove);
	search.ResetState(true);

	params.depth = 1;
	params.multipv = 1000;
	lines = search.SearchMultiPVSinglethreaded(root, params);
	CheckLines(root, lines, 20, 1);
	params.multipv = 0;
	CheckLines(root, search.SearchMultiPVSinglethreaded(root, params), 1, 1);

	Position mate("7k/6Q1/6K1/8/8/8/8/8 b - - 0 1");
	assert(search.SearchMultiPVSinglethreaded(mate, params).empty());
	Position mating("7k/8/5KQ1/8/8/8/8/8 w - - 0 1");
	params.multipv = 3;
	auto matingLines = search.SearchMultiPVSinglethreaded(mating, params);
	CheckLines(mating, matingLines, 3, 1);
	assert(IsWinningMateScore(matingLines[0].score));
	std::atomic<bool> stop{true};
	assert(search.SearchMultiPVSinglethreaded(root, params, &stop).empty());
	params.depth = 0;
	params.nodes = 1;
	params.multipv = 4;
	CheckLines(root, search.SearchMultiPVSinglethreaded(root, params), 4, 1);
	params.nodes = 0;
	params.softnodes = 1;
	CheckLines(root, search.SearchMultiPVSinglethreaded(root, params), 4, 1);
	params.softnodes = 0;
	params.movetime = 1;
	params.multipv = 20;
	auto timed = search.SearchMultiPVSinglethreaded(root, params);
	assert(timed.size() == 20 && timed[0].depth >= 1);
	CheckLines(root, timed, 20, timed[0].depth);
	params.movetime = 0;
	params.multipv = 4;
	params.depth = 1;
	search.ResetState(true);
	auto depthOne = search.SearchMultiPVSinglethreaded(root, params);
	assert(depthOne.size() == 4 && depthOne[0].nodes > 0);
	search.ResetState(true);
	params.depth = 5;
	params.nodes = depthOne[0].nodes + 1;
	auto interrupted = search.SearchMultiPVSinglethreaded(root, params);
	CheckLines(root, interrupted, 4, 1);
	for (size_t i = 0; i < interrupted.size(); ++i) {
		assert(interrupted[i].score == depthOne[i].score);
		assert(interrupted[i].pv == depthOne[i].pv);
	}
	stop.store(false);
	params.nodes = 0;
	params.depth = 0;
	params.multipv = 20;
	std::thread stopper([&] {
		std::this_thread::sleep_for(std::chrono::milliseconds(1));
		stop.store(true);
	});
	const auto start = std::chrono::steady_clock::now();
	auto stopped = search.SearchMultiPVSinglethreaded(root, params, &stop);
	stopper.join();
	assert(std::chrono::steady_clock::now() - start < std::chrono::seconds(5));
	if (!stopped.empty()) CheckLines(root, stopped, 20, stopped[0].depth);
	params.nodes = 0;
	params.depth = 2;
	const Results legacy = search.SearchSinglethreaded(root, params);
	assert(legacy.depth == 2 && !legacy.pv.empty());
	search.StopThreads();
}
