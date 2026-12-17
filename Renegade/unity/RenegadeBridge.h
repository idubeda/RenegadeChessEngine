#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

int renegade_init(void);
// Initialize the legacy engine with the requested hash, without first allocating
// the default hash. If already initialized, leave the existing engine unchanged.
int renegade_init_with_hash_mb(int megabytes);
void renegade_shutdown(void);
void renegade_set_hash_mb(int megabytes);
int renegade_try_set_hash_mb(int megabytes);
void renegade_set_chess960(int enabled);
int renegade_try_set_chess960(int enabled);
void renegade_new_game(void);
int renegade_set_startpos(void);
int renegade_set_fen(const char* fen);
int renegade_push_move(const char* move);
int renegade_get_fen(char* buffer, int buffer_size);
int renegade_get_legal_moves(char* buffer, int buffer_size);
int renegade_get_game_state(void);
int renegade_search(int depth, int movetime_ms, char* best_move, int buffer_size, int* score_cp, int* depth_reached);
// Zero disables a limit; at least one must be positive. The first depth always completes.
int renegade_search_with_nodes(int depth, int movetime_ms, int64_t nodes, int64_t softnodes,
	char* best_move, int buffer_size, int* score_cp, int* depth_reached);
// WDL values are model estimates per 1000 from the root side to move.
int renegade_search_with_analysis(int depth, int movetime_ms, int64_t nodes, int64_t softnodes,
	char* best_move, int best_move_size, char* pv, int pv_size,
	int* score_cp, int* depth_reached, int* win, int* draw, int* loss);
typedef struct renegade_analysis_line {
	int score_cp;
	int depth;
	int win;
	int draw;
	int loss;
} renegade_analysis_line;
// multipv must be 1..256, line_capacity must be at least multipv.
// Returns the number of lines, or -1 on failure. PVs are newline-separated UCI move lists.
int renegade_analyse(int depth, int movetime_ms, int64_t nodes, int64_t softnodes,
	int multipv, renegade_analysis_line* lines, int line_capacity, char* pvs, int pvs_size);
int renegade_static_eval_cp(void);
void renegade_stop_search(void);

typedef struct renegade_context renegade_context;
enum {
	RENEGADE_CONTEXT_ERROR = -1,
	RENEGADE_CONTEXT_CANCELLED = -2,
	RENEGADE_CONTEXT_BUSY = -3,
	RENEGADE_CONTEXT_ALLOCATION_FAILED = -4,
	RENEGADE_CONTEXT_VARIANT_CONFLICT = -5
};
// Contexts currently support standard chess only. The caller must join all
// operations before destruction and prevent calls beginning during destruction.
// Returns an explicit status; on failure *context is set to NULL.
int renegade_context_create(int hash_mb, renegade_context** context);
int renegade_context_destroy(renegade_context* context);
int renegade_context_set_hash_mb(renegade_context* context, int hash_mb);
int renegade_context_reset(renegade_context* context);
int renegade_context_set_fen(renegade_context* context, const char* fen);
int renegade_context_push(renegade_context* context, const char* uci_move);
int renegade_context_get_fen(renegade_context* context, char* buffer, int size);
// Prepare before dispatch; stop also cancels a prepared but not yet started search.
int renegade_context_prepare(renegade_context* context);
int renegade_context_analyse(renegade_context* context, int depth, int movetime_ms,
	int64_t nodes, int64_t softnodes, int multipv, renegade_analysis_line* lines,
	int line_capacity, char* variations, int variations_size);
int renegade_context_is_searching(const renegade_context* context);
int renegade_context_stop(renegade_context* context);

#ifdef __cplusplus
}
#endif
