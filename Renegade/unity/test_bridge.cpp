#include "RenegadeBridge.h"
#include "../Search.h"
#include "../Utils.h"

#include <atomic>
#include <cassert>
#include <chrono>
#include <cstring>
#include <sstream>
#include <thread>

int main() {
#ifdef RENEGADE_TESTING
	Transpositions::FailNextAllocationForTesting();
	assert(renegade_init_with_hash_mb(16) == RENEGADE_CONTEXT_ALLOCATION_FAILED);
	Transpositions table;
	const uint64_t testHash = UINT64_C(0x123456789abcdef0);
	table.Store(testHash, 10, 123, ScoreType::Exact, 0, Move(), 0, false);
	TranspositionEntry stored{};
	assert(table.Probe(testHash, stored, 0) && stored.score == 123);
	Transpositions::FailNextAllocationForTesting();
	assert(!table.TrySetSize(2, 1));
	assert(table.Probe(testHash, stored, 0) && stored.score == 123);
#endif
	const auto [neutralWin, neutralDraw, neutralLoss] = GetWDL(0, 64);
	assert(neutralWin == neutralLoss);
	assert(neutralWin + neutralDraw + neutralLoss == 1000);
	const auto [win, draw, loss] = GetWDL(363, 64);
	const auto [reverseWin, reverseDraw, reverseLoss] = GetWDL(-363, 64);
	assert(win == reverseLoss && draw == reverseDraw && loss == reverseWin);
	assert(win > neutralWin && loss < neutralLoss);
	assert(win + draw + loss == 1000);

	assert(renegade_init_with_hash_mb(0) == RENEGADE_CONTEXT_ERROR);
	assert(renegade_init_with_hash_mb(257) == RENEGADE_CONTEXT_ERROR);
	assert(renegade_init_with_hash_mb(16) == 0);
	assert(renegade_init() == 0);
#ifdef RENEGADE_TESTING
	Transpositions::FailNextAllocationForTesting();
	assert(renegade_try_set_hash_mb(1) == RENEGADE_CONTEXT_ALLOCATION_FAILED);
	assert(renegade_try_set_hash_mb(1) == 0);
#endif
	renegade_context* left = nullptr;
	renegade_context* right = nullptr;
	renegade_context* third = nullptr;
#ifdef RENEGADE_TESTING
	Transpositions::FailNextAllocationForTesting();
	assert(renegade_context_create(1, &left) == RENEGADE_CONTEXT_ALLOCATION_FAILED && !left);
#endif
	std::thread createLeft([&] { assert(renegade_context_create(1, &left) == 0); });
	std::thread createRight([&] { assert(renegade_context_create(1, &right) == 0); });
	createLeft.join();
	createRight.join();
	assert(renegade_context_create(1, &third) == 0);
	assert(renegade_try_set_chess960(1) == RENEGADE_CONTEXT_VARIANT_CONFLICT);
	assert(renegade_context_push(left, "e2e4") == 1);
	assert(renegade_context_push(right, "d2d4") == 1);
	char leftFen[128], rightFen[128];
	assert(renegade_context_get_fen(left, leftFen, sizeof(leftFen)) == 0);
	assert(renegade_context_get_fen(right, rightFen, sizeof(rightFen)) == 0);
	assert(std::strstr(leftFen, "4P3") && std::strstr(rightFen, "3P4"));
	assert(renegade_context_set_fen(third, "not a fen") == RENEGADE_CONTEXT_ERROR);
	assert(renegade_context_set_fen(third, leftFen) == 0);
#ifdef RENEGADE_TESTING
	Transpositions::FailNextAllocationForTesting();
	assert(renegade_context_set_hash_mb(left, 2) == RENEGADE_CONTEXT_ALLOCATION_FAILED);
#endif
	assert(renegade_context_prepare(left) == 0);
	assert(renegade_context_set_hash_mb(left, 2) == RENEGADE_CONTEXT_BUSY);
	assert(renegade_context_destroy(left) == RENEGADE_CONTEXT_BUSY);
	assert(renegade_context_stop(left) == 0);
	renegade_analysis_line leftLines[3]{}, rightLines[3]{}, thirdLines[3]{};
	char leftPvs[6144], rightPvs[6144], thirdPvs[6144];
	assert(renegade_context_analyse(left, 2, 0, 0, 0, 3, leftLines, 3, leftPvs, sizeof(leftPvs)) == RENEGADE_CONTEXT_CANCELLED);
	assert(renegade_context_prepare(left) == 0);
	assert(renegade_context_prepare(right) == 0);
	assert(renegade_context_prepare(third) == 0);
	std::thread leftSearch([&] { assert(renegade_context_analyse(left, 3, 0, 0, 0, 3, leftLines, 3, leftPvs, sizeof(leftPvs)) == 3); });
	std::thread rightSearch([&] { assert(renegade_context_analyse(right, 3, 0, 0, 0, 3, rightLines, 3, rightPvs, sizeof(rightPvs)) == 3); });
	std::thread thirdSearch([&] { assert(renegade_context_analyse(third, 3, 0, 0, 0, 3, thirdLines, 3, thirdPvs, sizeof(thirdPvs)) == 3); });
	leftSearch.join();
	rightSearch.join();
	thirdSearch.join();
	assert(leftLines[0].depth == 3 && rightLines[0].depth == 3 && thirdLines[0].depth == 3);
	assert(renegade_context_set_hash_mb(left, 2) == 0);
	assert(renegade_context_prepare(left) == 0);
	assert(renegade_context_prepare(right) == 0);
	std::atomic<int> contextResult{0};
	std::atomic<int> rightResult{0};
	std::thread longSearch([&] {
		contextResult.store(renegade_context_analyse(left, 0, 30000, 0, 0, 3, leftLines, 3, leftPvs, sizeof(leftPvs)));
	});
	std::thread otherSearch([&] {
		rightResult.store(renegade_context_analyse(right, 0, 30000, 0, 0, 3, rightLines, 3, rightPvs, sizeof(rightPvs)));
	});
	const auto contextDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
	while ((!renegade_context_is_searching(left) || !renegade_context_is_searching(right))
		&& std::chrono::steady_clock::now() < contextDeadline)
		std::this_thread::yield();
	assert(renegade_context_is_searching(left) && renegade_context_is_searching(right));
	char legacyMove[16];
	int legacyScore, legacyDepth;
	assert(renegade_search(2, 0, legacyMove, sizeof(legacyMove), &legacyScore, &legacyDepth) == 0);
	assert(legacyDepth == 2 && renegade_context_is_searching(left) && renegade_context_is_searching(right));
	assert(renegade_context_reset(left) == RENEGADE_CONTEXT_BUSY);
	assert(renegade_context_stop(left) == 0);
	longSearch.join();
	assert(contextResult.load() == RENEGADE_CONTEXT_CANCELLED);
	assert(renegade_context_is_searching(right));
	assert(renegade_context_stop(right) == 0);
	otherSearch.join();
	assert(rightResult.load() == RENEGADE_CONTEXT_CANCELLED);
	assert(renegade_context_destroy(left) == 0);
	assert(renegade_context_destroy(right) == 0);
	assert(renegade_context_prepare(third) == 0);
	assert(renegade_context_stop(third) == 0);
	assert(renegade_context_destroy(third) == 0);
	renegade_set_hash_mb(1);
	renegade_new_game();
	assert(renegade_set_startpos() == 0);
	char fen[128];
	char moves[2048];
	assert(renegade_get_fen(fen, sizeof(fen)) == 0);
	assert(std::strcmp(fen, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1") == 0);
	assert(renegade_get_legal_moves(moves, sizeof(moves)) == 20);
	assert(std::strstr(moves, "e2e4") != nullptr);
	assert(renegade_get_legal_moves(moves, 1) == -1);
	assert(renegade_push_move("e2e5") == 0);
	assert(renegade_push_move("i2e4") == 0);
	assert(renegade_push_move("e2e4q") == 0);
	assert(renegade_push_move("e2e4") == 1);
	assert(renegade_get_fen(fen, sizeof(fen)) == 0);
	assert(std::strstr(fen, " b ") != nullptr);

	assert(renegade_set_fen("r3k2r/8/8/8/8/8/8/R3K2R w KQkq - 42 1") == 0);
	assert(renegade_push_move("e1g1") == 1);
	assert(renegade_get_fen(fen, sizeof(fen)) == 0);
	assert(std::strstr(fen, " - 43 1") != nullptr);
	assert(renegade_push_move("e8c8") == 1);
	assert(renegade_get_fen(fen, sizeof(fen)) == 0);
	assert(std::strstr(fen, " - 44 2") != nullptr);

	assert(renegade_set_startpos() == 0);
	assert(renegade_push_move("e2e4") == 1);
	assert(renegade_set_fen("not a fen") == -1);
	assert(renegade_set_fen("8/8/8/8/8/8/8/8 w - - 0 1") == -1);
	assert(renegade_set_fen("7k/8/8/8/8/8/8/K7 w K - 0 1") == -1);
	assert(renegade_set_fen("7k/8/8/8/8/8/8/K7 w - e2 0 1") == -1);
	assert(renegade_set_fen("7k/8/8/8/8/8/8/K7 w - - 999999999999 1") == -1);
	assert(renegade_get_fen(fen, sizeof(fen)) == 0);
	assert(std::strstr(fen, " b ") != nullptr);
	assert(renegade_set_fen("7k/6Q1/6K1/8/8/8/8/8 b - -") == 0);
	assert(renegade_get_game_state() == 1);
	assert(renegade_get_legal_moves(moves, sizeof(moves)) == 0);
	assert(std::strlen(moves) == 0);

	assert(renegade_set_startpos() == 0);
	char best[16];
	int score = 0, depth = 0;
	assert(renegade_search(0, 0, best, sizeof(best), &score, &depth) == -1);
	assert(renegade_search(2, 0, best, sizeof(best), &score, &depth) == 0);
	assert(depth == 2);
	assert(renegade_push_move(best) == 1);
	assert(renegade_set_startpos() == 0);
	renegade_new_game();
	Search reference;
	reference.TranspositionTable.SetSize(1, 1);
	SearchParams params{};
	params.depth = 3;
	const Results expected = reference.SearchSinglethreaded(Position(), params);
	const auto [expectedWin, expectedDraw, expectedLoss] = GetWDL(expected.score, expected.ply);
	char pv[2048];
	int actualWin = 0, actualDraw = 0, actualLoss = 0;
	assert(renegade_search_with_analysis(3, 0, 0, 0, best, sizeof(best), pv, sizeof(pv),
		&score, &depth, &actualWin, &actualDraw, &actualLoss) == 0);
	assert(std::strcmp(best, expected.BestMove().ToString(false).c_str()) == 0);
	std::string expectedPv;
	for (const Move& move : expected.pv) {
		if (!expectedPv.empty()) expectedPv += ' ';
		expectedPv += move.ToString(false);
	}
	assert(pv == expectedPv);
	assert(score == ToCentipawns(expected.score, expected.ply) && depth == expected.depth);
	assert(actualWin == expectedWin && actualDraw == expectedDraw && actualLoss == expectedLoss);
	assert(renegade_search_with_analysis(1, 0, 0, 0, best, sizeof(best), pv, 1,
		&score, &depth, &actualWin, &actualDraw, &actualLoss) == -1);
	assert(renegade_search_with_analysis(1, 0, 0, 0, best, sizeof(best), pv, sizeof(pv),
		&score, &depth, nullptr, &actualDraw, &actualLoss) == -1);
	renegade_analysis_line lines[3]{};
	char variations[6144];
	assert(renegade_analyse(0, 0, 0, 0, 3, lines, 3, variations, sizeof(variations)) == -1);
	assert(renegade_analyse(3, 0, 0, 0, 0, lines, 3, variations, sizeof(variations)) == -1);
	assert(renegade_analyse(3, 0, 0, 0, 3, lines, 2, variations, sizeof(variations)) == -1);
	assert(renegade_analyse(1, 0, 0, 0, 3, lines, 3, variations, 1) == -1);
	renegade_new_game();
	assert(renegade_analyse(2, 0, 0, 0, 1, lines, 3, variations, sizeof(variations)) == 1);
	renegade_new_game();
	assert(renegade_analyse(3, 0, 0, 0, 3, lines, 3, variations, sizeof(variations)) == 3);
	assert(renegade_get_fen(fen, sizeof(fen)) == 0);
	assert(std::strcmp(fen, "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1") == 0);
	std::vector<std::string> variationsList;
	std::istringstream variationStream(variations);
	for (std::string variation; std::getline(variationStream, variation);) variationsList.push_back(variation);
	assert(variationsList.size() == 3);
	std::vector<std::string> roots;
	for (int i = 0; i < 3; ++i) {
		assert(lines[i].depth == 3);
		assert(lines[i].win + lines[i].draw + lines[i].loss == 1000);
		if (i > 0) assert(lines[i - 1].score_cp >= lines[i].score_cp);
		const auto movesInLine = Split(variationsList[i]);
		assert(!movesInLine.empty());
		for (const auto& root : roots) assert(root != movesInLine.front());
		roots.push_back(movesInLine.front());
		assert(renegade_set_startpos() == 0);
		for (const auto& move : movesInLine) assert(renegade_push_move(move.c_str()) == 1);
	}
	assert(renegade_set_fen("7k/5K2/8/8/8/8/8/8 b - - 0 1") == 0);
	assert(renegade_analyse(2, 0, 0, 0, 3, lines, 3, variations, sizeof(variations)) == 1);
	assert(renegade_set_fen("7k/6Q1/6K1/8/8/8/8/8 b - - 0 1") == 0);
	assert(renegade_analyse(2, 0, 0, 0, 3, lines, 3, variations, sizeof(variations)) == -1);
	assert(renegade_set_startpos() == 0);
	reference.StopThreads();
	assert(renegade_search_with_nodes(0, 0, 0, 0, best, sizeof(best), &score, &depth) == -1);
	assert(renegade_search_with_nodes(2, 0, -1, 0, best, sizeof(best), &score, &depth) == -1);
	assert(renegade_search_with_nodes(2, 0, 0, -1, best, sizeof(best), &score, &depth) == -1);
	renegade_new_game();
	assert(renegade_search_with_nodes(6, 0, 1, 0, best, sizeof(best), &score, &depth) == 0);
	assert(depth == 1 && renegade_push_move(best) == 1);
	assert(renegade_set_startpos() == 0);
	renegade_new_game();
	assert(renegade_search_with_nodes(0, 0, 1, 0, best, sizeof(best), &score, &depth) == 0);
	assert(depth == 1 && renegade_push_move(best) == 1);
	assert(renegade_set_startpos() == 0);
	renegade_new_game();
	assert(renegade_search_with_nodes(0, 0, 0, 1, best, sizeof(best), &score, &depth) == 0);
	assert(depth == 1 && renegade_push_move(best) == 1);
	assert(renegade_set_startpos() == 0);
	renegade_new_game();
	assert(renegade_search_with_nodes(4, 0, INT64_C(4294967297), INT64_C(4294967297), best, sizeof(best), &score, &depth) == 0);
	assert(depth == 4);
	std::atomic<bool> done = false;
	int searchStatus = -1;
	std::thread worker([&] {
		searchStatus = renegade_search(0, 30000, best, sizeof(best), &score, &depth);
		done.store(true);
	});
	const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
	while (!done.load() && std::chrono::steady_clock::now() < deadline) {
		renegade_stop_search();
		std::this_thread::yield();
	}
	assert(done.load());
	worker.join();
	assert(searchStatus == 0 && depth >= 1);
	assert(renegade_push_move(best) == 1);

	assert(renegade_set_startpos() == 0);
	done.store(false);
	int lineCount = -1;
	std::thread analysisWorker([&] {
		lineCount = renegade_analyse(0, 30000, 0, 0, 3, lines, 3, variations, sizeof(variations));
		done.store(true);
	});
	std::this_thread::sleep_for(std::chrono::milliseconds(100));
	const auto analysisDeadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
	while (!done.load() && std::chrono::steady_clock::now() < analysisDeadline) {
		renegade_stop_search();
		std::this_thread::yield();
	}
	assert(done.load());
	analysisWorker.join();
	assert(lineCount == -1 || lineCount == 3);
	if (lineCount == 3)
		for (const auto& line : lines) assert(line.depth >= 1 && line.depth == lines[0].depth);

	renegade_set_chess960(1);
	assert(renegade_context_create(1, &left) == RENEGADE_CONTEXT_VARIANT_CONFLICT && !left);
	assert(renegade_set_fen("r3k2r/8/8/8/8/8/8/R3K2R w HAha - 0 1") == 0);
	assert(renegade_get_legal_moves(moves, sizeof(moves)) > 0);
	assert(std::strstr(moves, "e1h1") != nullptr);
	assert(renegade_push_move("e1h1") == 1);
	assert(renegade_get_fen(fen, sizeof(fen)) == 0);
	assert(std::strstr(fen, "R4RK1") != nullptr);
	renegade_shutdown();
	assert(renegade_init() == 0);
	renegade_shutdown();
}
