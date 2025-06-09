#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include "asset.h"
#include "body.h"
#include "vector.h"
#include "state.h"

// Constants for game physics and behavior
static const double EPSILON = 0.001;
static const double MIN_SPEED = 1e-6;
static const double FREE_KICK_DISTANCE = 50.0;
static const double PUSH_DISTANCE = 5.0;
static const double GOAL_Y_MIN = 180;
static const double GOAL_Y_MAX = 240;
static const double CORNER_POSITION_Y_HIGH = 450;
static const double SHOOTER_X_POS = 130;
static const double SHOOTER_Y_POS = 200;
static const double PENALTY_X_POS = 500;
static const double SIDELINE_PLAYERS_X_TEAM1 = 850;
static const double SIDELINE_PLAYERS_X_TEAM2 = 100;
static const double GOAL_KICK_X_TEAM1 = 130;
static const double GOAL_KICK_X_TEAM2 = 870;
static const double GOAL_KICK_Y = 200;
const char *SOCCER_FIELD_PATH = "assets/soccer-field-307046_1280.png";

/**
 * Calculates the distance between two points.
 */
double distance_between(vector_t p1, vector_t p2) {
    vector_t diff = vec_subtract(p1, p2);
    return vec_get_length(diff);
}

/**
 * Creates a unit vector in the same direction as the input vector.
 */
static vector_t unit_vector(vector_t v) {
    double len = vec_get_length(v);
    if (len < EPSILON) {
        return (vector_t){1, 0};
    }
    return (vector_t){v.x/len, v.y/len};
}

/**
 * Handles the process of setting up a free kick.
 */
static void handle_free_kick(state_t *state, player_info_t *current, 
                           player_info_t *opponent) {
    assert(state != NULL);
    assert(current != NULL);
    assert(opponent != NULL);
    
    state->free_kick_timer = 3.0;
    asset_make_sound_chunks(REF_SOUND_PATH);

    body_set_velocity(opponent->player_body, VEC_ZERO);
            
    vector_t holder_c = body_get_centroid(current->player_body);
    vector_t opponent_c = body_get_centroid(opponent->player_body);
    double center_dist = distance_between(holder_c, opponent_c);
    
    if (center_dist < MIN_SPEED) {
        opponent_c.x += 1.0;
        center_dist = 1.0;
    }
    
    vector_t push_dir = {
        (opponent_c.x - holder_c.x) / center_dist,
        (opponent_c.y - holder_c.y) / center_dist
    };
    
    double kick_distance = POSSESSION_RADIUS + FREE_KICK_DISTANCE;
    vector_t new_opp_pos = {
        holder_c.x + push_dir.x * kick_distance,
        holder_c.y + push_dir.y * kick_distance
    };
    body_set_centroid(opponent->player_body, new_opp_pos);

    body_set_centroid(state->ball, holder_c);
    body_set_velocity(state->ball, VEC_ZERO);
    state->ball_holder = current;
}

/**
 * Updates which player on each team is closest to the ball.
 */
void update_active_players(state_t *state) {
    assert(state != NULL);
    
    player_info_t *prev_one = state->active_one;
    player_info_t *prev_two = state->active_two;

    player_info_t *new_one = NULL;
    player_info_t *new_two = NULL;
    double best_one = __DBL_MAX__, best_two = __DBL_MAX__;

    vector_t ball_c = body_get_centroid(state->ball);

    for (size_t i = 0; i < list_size(state->team_players); i++) {
        player_info_t *info = list_get(state->team_players, i);
        double d = distance_between(ball_c, body_get_centroid(info->player_body));

        if (info->team == TEAM_ONE && d < best_one) {
            best_one = d;
            new_one = info;
        } 
        else if (info->team == TEAM_TWO && d < best_two) {
            best_two = d;
            new_two = info;
        }
    }

    if (prev_one != NULL && prev_one != new_one) {
        body_set_velocity(prev_one->player_body, VEC_ZERO);
    }
    if (prev_two != NULL && prev_two != new_two) {
        body_set_velocity(prev_two->player_body, VEC_ZERO);
    }

    state->active_one = new_one;
    state->active_two = new_two;
}

/**
 * Makes the player kick the ball with specified speed and direction.
 */
void kick_ball(state_t *state, double speed, double tilt_angle) {
    assert(state != NULL);
    
    if (state->ball_holder == NULL) {
        return;
    }

    body_t *pbody = state->ball_holder->player_body;
    vector_t raw_v = body_get_velocity(pbody);
    vector_t dir;
    asset_make_sound_chunks(KICK_SOUND_PATH);

    if (state->in_penalties) {
        // Penalty-only: always shoot "to the left," with possible tilt
        double tilt = rand_double(0.0, 1.0);
        if (raw_v.y > EPSILON) {
            tilt = tilt_angle;
        }
        if (raw_v.y < -EPSILON) {
            tilt = -tilt_angle;
        }
        double base_x = -1.0; 
        dir = unit_vector((vector_t){ base_x, tilt });
    }
    else if (fabs(raw_v.x) > EPSILON || fabs(raw_v.y) > EPSILON) {
        // If moving, shoot in that direction
        dir = unit_vector(raw_v);
    }
    else {
        // If they have a last_move from holding a key, use that
        if (fabs(state->last_move.x) > EPSILON || fabs(state->last_move.y) > EPSILON) {
            dir = unit_vector(state->last_move);
        }
        // Otherwise, default to team-specific forward direction
        else {
            if (state->ball_holder->team == TEAM_ONE) {
                dir = (vector_t){1, 0};
            } else {
                dir = (vector_t){-1, 0};
            }
        }
    }

    // Record last touch for goal/corner logic
    state->last_touch = state->ball_holder->team;

    // Launch the ball
    body_set_velocity(state->ball, (vector_t){ 
        dir.x * speed, 
        dir.y * speed 
    });
    
    vector_t bc = body_get_centroid(state->ball);
    bc.x += dir.x * POSSESSION_RADIUS;
    bc.y += dir.y * POSSESSION_RADIUS;
    body_set_centroid(state->ball, bc);

    state->ball_holder = NULL;
}

/**
 * Checks if a player can grab the ball and updates possession.
 */
void maybe_grab_ball(state_t *state) {
    assert(state != NULL);
    
    if (state->pass_target != NULL) {
        return;  
    }
    
    vector_t ball_v = body_get_velocity(state->ball);
    vector_t ball_c = body_get_centroid(state->ball);

    // Handle case where ball is already possessed
    if (state->ball_holder != NULL) {
        player_info_t *current = state->ball_holder;
        team_id_t their_team = current->team;
        player_info_t *opponent = NULL;

        if (their_team == TEAM_ONE) {
            opponent = state->active_two;
        } else {
            opponent = state->active_one;
        }

        if (fabs(ball_v.x) > CATCHABLE_SPEED || fabs(ball_v.y) > CATCHABLE_SPEED) {
            return;
        }

        // Check for tackles
        if (opponent != NULL) {
            vector_t opp_c = body_get_centroid(opponent->player_body);
            double d = distance_between(ball_c, opp_c);

            if (d < POSSESSION_RADIUS) {
                vector_t holder_vel = body_get_velocity(current->player_body);
                double holder_speed = sqrt(holder_vel.x * holder_vel.x + 
                                         holder_vel.y * holder_vel.y);

                // Handle free kick
                if (holder_speed < MIN_SPEED) {
                    handle_free_kick(state, current, opponent);
                    return;
                }

                // Handle successful tackle
                player_info_t *old_holder = state->ball_holder;
                state->ball_holder = opponent;
                vector_t new_holder_c = body_get_centroid(opponent->player_body);
                vector_t old_c = body_get_centroid(old_holder->player_body);

                vector_t dir = {
                    old_c.x - new_holder_c.x,
                    old_c.y - new_holder_c.y
                };
                
                dir = unit_vector(dir); 
                vector_t pushed_pos = {
                    new_holder_c.x + dir.x * (POSSESSION_RADIUS + PUSH_DISTANCE),
                    new_holder_c.y + dir.y * (POSSESSION_RADIUS + PUSH_DISTANCE)
                };
                
                body_set_centroid(old_holder->player_body, pushed_pos);
                body_set_centroid(state->ball, opp_c);
                body_set_velocity(state->ball, VEC_ZERO);
                
                if (opponent->team == TEAM_ONE) {
                    state->active_one = opponent;
                } else {
                    state->active_two = opponent;
                }
                return;  
            }
        }

        // Keep ball with current holder
        vector_t holder_c = body_get_centroid(current->player_body);
        body_set_centroid(state->ball, holder_c);
        body_set_velocity(state->ball, VEC_ZERO);
        return;
    }

    // Check if any player can take possession of loose ball
    for (size_t i = 0; i < list_size(state->team_players); i++) {
        player_info_t *p = list_get(state->team_players, i);
        if (p == NULL) {
            continue;
        }

        vector_t pc = body_get_centroid(p->player_body);
        double d = distance_between(ball_c, pc);

        if (d < POSSESSION_RADIUS) {
            state->ball_holder = p;
            body_set_centroid(state->ball, pc);
            body_set_velocity(state->ball, VEC_ZERO);
            break; 
        }
    }

    // Don't try to catch fast balls
    if (fabs(ball_v.x) > CATCHABLE_SPEED || fabs(ball_v.y) > CATCHABLE_SPEED) {
        return;
    }

    // Check if active players can take possession
    player_info_t *candidates[2] = { state->active_one, state->active_two };

    for (int k = 0; k < 2; k++) {
        player_info_t *p = candidates[k];
        if (p == NULL) {
            continue;
        }
        vector_t pc = body_get_centroid(p->player_body);
        if (distance_between(ball_c, pc) < POSSESSION_RADIUS) {
            state->ball_holder = p;
            body_set_centroid(state->ball, pc);
            body_set_velocity(state->ball, VEC_ZERO);
            break;
        }
    }
}

/**
 * Finds the nearest teammate to pass the ball to.
 */
player_info_t *nearest_teammate_in_range(state_t *state, player_info_t *kicker) {
    assert(state != NULL);
    assert(kicker != NULL);
    
    player_info_t *best = NULL;
    double best_d = PASS_SEARCH_RADIUS;          

    vector_t kc = body_get_centroid(kicker->player_body);

    for (size_t i = 0; i < list_size(state->team_players); i++) {
        player_info_t *cand = list_get(state->team_players, i);
        if (cand == kicker || cand->team != kicker->team) {
            continue;
        }

        double d = distance_between(kc, body_get_centroid(cand->player_body));

        if (d < best_d) {
            best_d = d;
            best = cand;
        }
    }
    return best;
}

/**
 * Passes the ball to a teammate or kicks it forward.
 */
void pass_ball(state_t *state) {
    assert(state != NULL);
    
    player_info_t *kicker = state->ball_holder;
    if (kicker == NULL) {
        return;
    }
    
    player_info_t *target = nearest_teammate_in_range(state, kicker);

    if (target == NULL) {
        kick_ball(state, PASS_SPEED, 0.0);
        return;
    }

    state->pass_target = target;     
    state->ball_holder = NULL; 

    vector_t kc = body_get_centroid(kicker->player_body);
    vector_t tc = body_get_centroid(target->player_body);

    vector_t dir = unit_vector((vector_t){tc.x - kc.x, tc.y - kc.y});

    body_set_centroid(state->ball, (vector_t){
        kc.x + dir.x * POSSESSION_RADIUS,
        kc.y + dir.y * POSSESSION_RADIUS
    });
    
    asset_make_sound_chunks(KICK_SOUND_PATH);

    body_set_velocity(state->ball, (vector_t){
        dir.x * PASS_SPEED, 
        dir.y * PASS_SPEED
    });
    
    asset_make_sound_chunks(KICK_SOUND_PATH);
}

/**
 * Checks if a passed ball has reached its target.
 */
void maybe_complete_pass(state_t *state) {
    assert(state != NULL);
    
    if (state->pass_target == NULL) {
        return;                 
    }

    vector_t bc = body_get_centroid(state->ball);
    vector_t tc = body_get_centroid(state->pass_target->player_body);

    if (distance_between(bc, tc) < POSSESSION_RADIUS) {
        body_set_centroid(state->ball, tc);
        body_set_velocity(state->ball, VEC_ZERO);

        state->ball_holder = state->pass_target;    
        state->pass_target = NULL;                    
    }
}

/**
 * Shoots the ball with high velocity.
 */
void shoot_ball(state_t *state) {
    assert(state != NULL);
    kick_ball(state, SHOOT_SPEED, 0.0);  
}

/**
 * Creates the game assets for the field and ball.
 */
void handle_create_assets(state_t *state) {
    assert(state != NULL);
    
    asset_reset_asset_list();
    asset_make_image(SOCCER_FIELD_PATH, *sdl_get_rect(MIN.x, MIN.y + 50, MAX.x, MAX.y));
    asset_make_image_with_body(SOCCER_BALL, state->ball);
}

/**
 * Determines if there's a winner in the penalty shootout.
 */
bool check_penalty_winner(state_t *state) {
    assert(state != NULL);
    
    int rounds_done = state->penalty_round;    
    int score_one = state->score_one;
    int score_two = state->score_two;

    if (rounds_done < 6) {
        int kicks_one = (rounds_done + 1) / 2; 
        int kicks_two = rounds_done / 2; 
        int remain_one = 3 - kicks_one;
        int remain_two = 3 - kicks_two;

        int diff = score_one - score_two;
        if (diff > remain_two) {
            return true;
        }
        if (-diff > remain_one) {
            return true;
        }

        return false;
    }

    if (rounds_done == 6) {
        return score_one != score_two;
    }

    if (rounds_done > 6 && (rounds_done % 2 == 0)) {
        return score_one != score_two;
    }
    return false;
}

/**
 * Sets up the next player to take a penalty.
 */
void pick_next_shooter(state_t *state) {
    assert(state != NULL);
    
    size_t n = list_size(state->team_players);
    const double total_height = 300;
    const double top_y = 250 - total_height/2;
    const double spacing = total_height / (n - 1);

    // Position all players along the sideline
    for (size_t i = 0; i < list_size(state->team_players); i++) {
        player_info_t *info = list_get(state->team_players, i);
        vector_t p = body_get_centroid(info->player_body);
        p.x = PENALTY_X_POS;
        p.y = top_y + i * spacing;
        body_set_centroid(info->player_body, p);
        body_set_velocity(info->player_body, VEC_ZERO);
    }

    // Find next shooter from the correct team
    size_t start = state->shooter_index + 1;
    for (size_t k = 0; k < n; k++) {
        size_t idx = (start + k) % n;
        player_info_t *cand = list_get(state->team_players, idx);
        if ((state->next_shooter_is_one && cand->team == TEAM_ONE) ||
            (!state->next_shooter_is_one && cand->team == TEAM_TWO)) {
            state->shooter_index = idx;
            break;
        }
    }

    // Position shooter and ball
    player_info_t *shooter_info = list_get(state->team_players, state->shooter_index);
    body_t *shooter = shooter_info->player_body;

    body_set_centroid(shooter, (vector_t){ SHOOTER_X_POS, SHOOTER_Y_POS });
    body_set_velocity(shooter, VEC_ZERO);

    body_set_centroid(state->ball, (vector_t){ SHOOTER_X_POS, SHOOTER_Y_POS });
    body_set_velocity(state->ball, VEC_ZERO);

    if (shooter_info->team == TEAM_ONE) {
        state->active_one = shooter_info;
    } else {
        state->active_two = shooter_info;
    }

    state->ball_holder = shooter_info;
}

/**
 * Sets up the penalty shootout after a draw.
 */
void setup_penalty_shootout(state_t *state) {
    assert(state != NULL);
    
    size_t n = list_size(state->team_players);
    const double total_height = 300; 
    const double top_y = 250 - total_height/2;
    const double spacing = total_height / (n - 1);

    // Position all players along the sideline
    for (size_t i = 0; i < list_size(state->team_players); i++) {
        player_info_t *info = list_get(state->team_players, i);
        vector_t p = body_get_centroid(info->player_body);
        p.x = PENALTY_X_POS;
        p.y = top_y + i * spacing;
        body_set_centroid(info->player_body, p);
        body_set_velocity(info->player_body, VEC_ZERO);
    }

    // Team 1 shoots first
    state->next_shooter_is_one = true;
    
    // Find first shooter from team 1
    for (size_t i = 0; i < list_size(state->team_players); i++) {
        player_info_t *cand = list_get(state->team_players, i);
        if (cand->team == TEAM_ONE) {
            state->shooter_index = i;
            break;
        }
    }

    // Position shooter and ball
    player_info_t *shooter_info = list_get(state->team_players, state->shooter_index);
    body_t *shooter_body = shooter_info->player_body;

    body_set_centroid(shooter_body, (vector_t){ SHOOTER_X_POS, SHOOTER_Y_POS });
    body_set_velocity(shooter_body, VEC_ZERO);

    body_set_centroid(state->ball, (vector_t){ SHOOTER_X_POS, SHOOTER_Y_POS });
    body_set_velocity(state->ball, VEC_ZERO);

    // Reset penalty scores
    state->penalty_round = 0;
    state->score_one = 0;
    state->score_two = 0;
}

/**
 * Helper function to set up a kick (corner or goal kick) with common code
 */
static void setup_kick(state_t *state, vector_t kick_pos, team_id_t kicking_team, bool is_corner) {
    assert(state != NULL);
    
    // Position ball and reset ball state
    body_set_centroid(state->ball, kick_pos);
    body_set_velocity(state->ball, VEC_ZERO);
    state->ball_holder = NULL;

    // Find a player from kicking team to take the kick
    for (size_t i = 0; i < list_size(state->team_players); i++) {
        player_info_t *p = list_get(state->team_players, i);
        if (p->team == kicking_team) {
            body_set_centroid(p->player_body, kick_pos);
            body_set_velocity(p->player_body, VEC_ZERO);
            
            // Update active player reference
            if (kicking_team == TEAM_ONE) {
                state->active_one = p;
            } else {
                state->active_two = p;
            }
            break;
        }
    }

    // Handle corner-specific or goal-kick-specific setup
    if (is_corner) {
        // For corners, position nearby additional attacking players
        int placed = 0;
        double sideline_x;
        if (kicking_team == TEAM_ONE) {
            sideline_x = SIDELINE_PLAYERS_X_TEAM1;
        } else {
            sideline_x = SIDELINE_PLAYERS_X_TEAM2;
        }
        
        player_info_t *active;
        if (kicking_team == TEAM_ONE) {
            active = state->active_one;
        } else {
            active = state->active_two;
        }
        
        for (size_t i = 0; i < list_size(state->team_players) && placed < 2; i++) {
            player_info_t *p = list_get(state->team_players, i);
            if (p->team == kicking_team && p != active) {
                double yy = 175 + placed * 75;
                body_set_centroid(p->player_body, (vector_t){ sideline_x, yy });
                body_set_velocity(p->player_body, VEC_ZERO);
                placed++;
            }
        }
    } else {
        // For goal kicks, keep opposing players at a safe distance
        team_id_t opposing_team;
        if (kicking_team == TEAM_ONE) {
            opposing_team = TEAM_TWO;
        } else {
            opposing_team = TEAM_ONE;
        }
        
        for (size_t i = 0; i < list_size(state->team_players); i++) {
            player_info_t *opp = list_get(state->team_players, i);
            if (opp->team == opposing_team) {
                vector_t pcent = body_get_centroid(opp->player_body);
                
                if ((kicking_team == TEAM_ONE && pcent.x < kick_pos.x) || 
                    (kicking_team == TEAM_TWO && pcent.x > kick_pos.x)) {
                    
                    // Move opponents to a safe distance
                    if (kicking_team == TEAM_ONE) {
                        pcent.x = kick_pos.x + POSSESSION_RADIUS + FREE_KICK_DISTANCE;
                    } else {
                        pcent.x = kick_pos.x - POSSESSION_RADIUS - FREE_KICK_DISTANCE;
                    }
                    
                    body_set_centroid(opp->player_body, pcent);
                    body_set_velocity(opp->player_body, VEC_ZERO);
                }
            }
        }
    }
}

/**
 * Places the ball for a corner kick for team 2.
 */
void place_corner_kick_for_team_two(state_t *state) {
    assert(state != NULL);
    
    vector_t bc = body_get_centroid(state->ball);
    double corner_y;
    if (bc.y < 250) {
        corner_y = 0;
    } else {
        corner_y = CORNER_POSITION_Y_HIGH;
    }
    
    vector_t corner = { 50, corner_y };
    setup_kick(state, corner, TEAM_TWO, true);
}

/**
 * Places the ball for a corner kick for team 1.
 */
void place_corner_kick_for_team_one(state_t *state) {
    assert(state != NULL);
    
    vector_t bc = body_get_centroid(state->ball);
    double corner_y;
    if (bc.y < 250) {
        corner_y = 0;
    } else {
        corner_y = CORNER_POSITION_Y_HIGH;
    }
    
    vector_t corner = { 950, corner_y };
    setup_kick(state, corner, TEAM_ONE, true);
}

/**
 * Places the ball for a goal kick for team 2.
 */
void place_goal_kick_for_team_two(state_t *state) {
    assert(state != NULL);
    
    vector_t kick_pos = { GOAL_KICK_X_TEAM2, GOAL_KICK_Y };
    setup_kick(state, kick_pos, TEAM_TWO, false);
}

/**
 * Places the ball for a goal kick for team 1.
 */
void place_goal_kick_for_team_one(state_t *state) {
    assert(state != NULL);
    
    vector_t kick_pos = { GOAL_KICK_X_TEAM1, GOAL_KICK_Y };
    setup_kick(state, kick_pos, TEAM_ONE, false);
}
