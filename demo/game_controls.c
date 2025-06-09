#include <stdio.h>
#include <math.h>
#include <assert.h>
#include "sdl_wrapper.h"
#include "asset.h"
#include "state.h"

// Constants for player movement
static const double PLAYER_MOVE_SPEED = 100.0;
static const int MAX_TEAM_OPTIONS = NUM_TEAMS; // Match to actual roster size
static const vector_t SUB_ENTRY_POS = {50, 250}; // Position for substituted players
static const char TEAM1_PASS_KEY = 'z';
static const char TEAM1_SHOOT_KEY = 'x';
static const char TEAM1_SUB_KEY = 'q';
static const char TEAM2_PASS_KEY = 'm';
static const char TEAM2_SHOOT_KEY = 'n';
static const char TEAM2_SUB_KEY = 'b';

// Movement direction mapping
typedef struct {
    char key;
    vector_t direction;
} key_direction_t;

static const key_direction_t MOVEMENT_KEYS[] = {
    {'a', {-1, 0}},
    {'d', {1, 0}},
    {'w', {0, 1}},
    {'s', {0, -1}},
    {LEFT_ARROW, {-1, 0}},
    {RIGHT_ARROW, {1, 0}},
    {UP_ARROW, {0, 1}},
    {DOWN_ARROW, {0, -1}}
};

static const size_t NUM_MOVEMENT_KEYS = 8;

/**
 * Handles player movement controls for active players.
 */
static void handle_team_controls(char key, key_event_type_t type, state_t *state) {
    assert(state != NULL);
    
    player_info_t *target = NULL;
    if (key == 'a' || key == 'd' || key == 'w' || key == 's') {
        target = state->active_one;
    } else if (key == LEFT_ARROW || key == RIGHT_ARROW ||
               key == UP_ARROW || key == DOWN_ARROW) {
        target = state->active_two;
    } else {
        return;
    }
    
    if (target == NULL) {
        return;
    }

    vector_t player_vel = body_get_velocity(target->player_body);

    if (type == KEY_PRESSED) {
        for (size_t i = 0; i < NUM_MOVEMENT_KEYS; i++) {
            if (key == MOVEMENT_KEYS[i].key) {
                // Set velocity component based on direction
                if (MOVEMENT_KEYS[i].direction.x != 0) {
                    player_vel.x = MOVEMENT_KEYS[i].direction.x * PLAYER_MOVE_SPEED;
                } else {
                    player_vel.y = MOVEMENT_KEYS[i].direction.y * PLAYER_MOVE_SPEED;
                }
                state->last_move = MOVEMENT_KEYS[i].direction;
                break;
            }
        }
    } else if (type == KEY_RELEASED) {
        // Reset velocity component based on key
        for (size_t i = 0; i < NUM_MOVEMENT_KEYS; i++) {
            if (key == MOVEMENT_KEYS[i].key) {
                if (MOVEMENT_KEYS[i].direction.x != 0) {
                    player_vel.x = 0;
                } else {
                    player_vel.y = 0;
                }
                break;
            }
        }
    }

    body_set_velocity(target->player_body, player_vel);
}

/**
 * Handles team selection during the setup phase.
 */
static void handle_team_selection_key(state_t *state, char key, key_event_type_t type) {
    assert(state != NULL);
    
    if (state->stage != TEAM_SELECTION || type != KEY_PRESSED) {
        return;
    }

    // Player 1 selecting their team
    if (!state->team1_selected) {
        if (key >= '1' && key <= '0' + MAX_TEAM_OPTIONS) {
            size_t selected = key - '1';
            state->team1 = selected;
            state->team1_selected = true;
        }
    } 
    // Player 2 selecting their team
    else if (!state->team2_selected) {
        if (key >= '1' && key <= '0' + MAX_TEAM_OPTIONS) {
            size_t selected = key - '1';
            state->team2 = selected;
            state->team2_selected = true;
        }
    } 
    // Both players selected, ready to start
    else if (key == SPACE_BAR && state->team1_selected && state->team2_selected) {
        state->stage = LINE_UP;
        handle_create_assets(state);
        state->referee = create_ref(state->scene);
        
        state->team_players = list_init(NUM_PLAYERS * 2, free);
        assert(state->team_players != NULL);
        
        create_team(state->scene, state->team_players, TEAM_ONE, 
                   team_forward[state->team1]);
        create_team(state->scene, state->team_players, TEAM_TWO, 
                   team_opponent[state->team2]);
        team_linup(state);
    }
}

/**
 * Handles ball actions (pass, shoot) when a player has possession.
 */
static void handle_ball_actions(state_t *state, char key) {
    assert(state != NULL);
    
    if (state->ball_holder == NULL) {
        return;
    }
    
    team_id_t team = state->ball_holder->team;
    size_t index = get_rand_player(state, team);
    
    if (team == TEAM_ONE) {
        if (key == TEAM1_PASS_KEY) {
            pass_ball(state);
        } else if (key == TEAM1_SHOOT_KEY) {
            shoot_ball(state);
        } else if (key == TEAM1_SUB_KEY) {
            sub_player(state, index, SUB_ENTRY_POS, team_forward[state->team1]);
        }
    } else {
        if (key == TEAM2_PASS_KEY) {
            pass_ball(state);
        } else if (key == TEAM2_SHOOT_KEY) {
            shoot_ball(state);
        } else if (key == TEAM2_SUB_KEY) {
            sub_player(state, index, SUB_ENTRY_POS, team_opponent[state->team2]);
        }
    }
}

/**
 * Handles penalty kick controls.
 */
static void handle_penalty_controls(state_t *state, char key) {
    assert(state != NULL);
    
    bool should_kick = (state->next_shooter_is_one && key == TEAM1_SHOOT_KEY) || 
                       (!state->next_shooter_is_one && key == TEAM2_SHOOT_KEY);
    
    if (should_kick) {
        state->want_penalty_kick = true;
    }
}


void on_key(char key, key_event_type_t type, double held_time, state_t *state) {
    assert(state != NULL);
    
    // Don't process input during free kicks
    if (state->free_kick_timer > 0.0) {
        return;
    }

    // Handle specific game stages
    switch (state->stage) {
        case TEAM_SELECTION:
            handle_team_selection_key(state, key, type);
            return;
            
        case LINE_UP:
            if (type == KEY_PRESSED && key == '\r') {
                state->stage = GAME_STARTED;
                asset_make_audio(FANS_SOUND_PATH, -1);
                body_set_centroid(state->referee, (vector_t){500, 100});
                create_positions(state, 150, TEAM_ONE, true);
                create_positions(state, 750, TEAM_TWO, false);
            }
            return;
            
        case GAME_STARTED:
            // Handle movement
            if (type == KEY_PRESSED || type == KEY_RELEASED) {
                handle_team_controls(key, type, state);
            }
            
            // Handle ball actions
            if (type == KEY_PRESSED) {
                handle_ball_actions(state, key);
            }
            return;
            
        case PENALTIES:
            if (type == KEY_PRESSED) {
                handle_penalty_controls(state, key);
            }
            return;
            
        case GAME_OVER:
            // No controls during game over
            return;
    }
}
