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
	const auto [neutralWin, neutralDraw, neutralLoss] = GetWDL(0, 64);
	assert(neutralWin == neutralLoss);
	assert(neutralWin + neutralDraw + neutralLoss == 1000);
	const auto [win, draw, loss] = GetWDL(363, 64);
	const auto [reverseWin, reverseDraw, reverseLoss] = GetWDL(-363, 64);
	assert(win == reverseLoss && draw == reverseDraw && loss == reverseWin);
	assert(win > neutralWin && loss < neutralLoss);
	assert(win + draw + loss == 1000);

	assert(renegade_init() == 0);
	assert(renegade_init() == 0);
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
