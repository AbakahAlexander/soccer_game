#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "asset.h"

// Function declarations
static double distance_between(vector_t player, vector_t ball);
static vector_t unit(vector_t v);

static void update_active_players(state_t *state) {
  player_info_t *prev_one = state->active_one;
  player_info_t *prev_two = state->active_two;

  player_info_t *new_one  = NULL;
  player_info_t *new_two  = NULL;
  double best_one = __DBL_MAX__, best_two = __DBL_MAX__;

  vector_t ball_c = body_get_centroid(state->ball);

  for (size_t i = 0; i < list_size(state->team_players); i++) {
      player_info_t *info = list_get(state->team_players, i);
      double d = distance_between(ball_c,
                                  body_get_centroid(info->player_body));

      if (info->team == TEAM_ONE && d < best_one) {
          best_one = d;
          new_one  = info;
      } else if (info->team == TEAM_TWO && d < best_two) {
          best_two = d;
          new_two  = info;
      }
  }

  if (prev_one && prev_one != new_one) {
      body_set_velocity(prev_one->player_body, VEC_ZERO);
  }
  if (prev_two && prev_two != new_two) {
      body_set_velocity(prev_two->player_body, VEC_ZERO);
  }

  state->active_one = new_one;
  state->active_two = new_two;
}

static void kick_ball(state_t *state, double speed, double tilt_angle) {
  if (!state->ball_holder) return;

  body_t *pbody = state->ball_holder->player_body;
  vector_t raw_v = body_get_velocity(pbody);
  vector_t dir;
  asset_make_sound_chunks(KICK_SOUND_PATH);

  if (state->in_penalties) {
      // Penalty‐only: always shoot "to the left," but tilt up/down if the holder was moving vertically
      double tilt = rand_double(0.0, 1.0);
      if (raw_v.y >  0.001) tilt =  tilt_angle;
      if (raw_v.y < -0.001) tilt = -tilt_angle;
      double base_x = -1.0; 
      dir = unit((vector_t){ base_x, tilt });
  }
  else if (fabs(raw_v.x) > 0.001 || fabs(raw_v.y) > 0.001) {
      // If the ball_holder is currently moving, shoot in that direction exactly
      dir = unit(raw_v);
  }
  else {
      // 1) If they have a "last_move" from holding a key, use that:
      if (fabs(state->last_move.x) > 0.001 || fabs(state->last_move.y) > 0.001) {
          dir = unit(state->last_move);
      }
      // 2) Otherwise, default to "always shoot forward for your team":
      else {
          if (state->ball_holder->team == TEAM_ONE) {
              dir = (vector_t){1, 0};
          } else {
              dir = (vector_t){-1, 0};
          }
      }
  }

  // Record last touch for goal/corner logic:
  state->last_touch = state->ball_holder->team;

  // Launch the ball:
  body_set_velocity(state->ball, (vector_t){ dir.x * speed,
                                             dir.y * speed });
  vector_t bc = body_get_centroid(state->ball);
  bc.x += dir.x * POSSESSION_RADIUS;
  bc.y += dir.y * POSSESSION_RADIUS;
  body_set_centroid(state->ball, bc);

  state->ball_holder = NULL;
}

static void maybe_grab_ball(state_t *state) {
  if (state->pass_target) return;  
  vector_t ball_v = body_get_velocity(state->ball);
  vector_t ball_c = body_get_centroid(state->ball);

  if (state->ball_holder) {
    player_info_t *current = state->ball_holder;
    team_id_t their_team = current->team;
    player_info_t *opponent_candidate = NULL;

    if (their_team == TEAM_ONE){
      opponent_candidate = state->active_two;
    }
    else{
      opponent_candidate = state->active_one;
    }

    if (fabs(ball_v.x) > CATCHABLE_SPEED || fabs(ball_v.y) > CATCHABLE_SPEED) {
      return;
    }

    if (opponent_candidate != NULL) {
      vector_t opp_c = body_get_centroid(opponent_candidate->player_body);
      double d = distance_between(ball_c, opp_c);

      if (d < POSSESSION_RADIUS) {
        vector_t holder_vel = body_get_velocity(current->player_body);
        double holder_speed = sqrt(holder_vel.x * holder_vel.x +
                                   holder_vel.y * holder_vel.y);

        if (holder_speed < 1e-6) {

          //freekick detected
          state->free_kick_timer = 3.0;
          asset_make_sound_chunks(REF_SOUND_PATH);

          body_set_velocity(opponent_candidate->player_body, VEC_ZERO);
                    
          vector_t holder_c = body_get_centroid(current->player_body);
          vector_t q_c = opp_c;
          double center_dist = distance_between(holder_c, q_c);
          if (center_dist < 1e-6) {
            q_c.x += 1.0;
            center_dist = 1.0;
          }
          vector_t push_dir = {
            (q_c.x - holder_c.x) / center_dist,
            (q_c.y - holder_c.y) / center_dist
          };
          const double FREE_KICK_GAP = POSSESSION_RADIUS + 50.0;
          vector_t new_q_pos = {
            holder_c.x + push_dir.x * FREE_KICK_GAP,
            holder_c.y + push_dir.y * FREE_KICK_GAP
          };
          body_set_centroid(opponent_candidate->player_body, new_q_pos);

          body_set_centroid(state->ball, holder_c);
          body_set_velocity(state->ball, (vector_t){0, 0});
          state->ball_holder = current;
          return;
        }

        player_info_t *old_holder = state->ball_holder;
        state->ball_holder = opponent_candidate;
        vector_t new_holder_c = body_get_centroid(opponent_candidate->player_body);
        vector_t old_c = body_get_centroid(old_holder->player_body);

        vector_t dir = (vector_t){
          old_c.x - new_holder_c.x,
          old_c.y - new_holder_c.y
        };
        dir = unit(dir); 
        vector_t pushed_pos = (vector_t){
          new_holder_c.x + dir.x * (POSSESSION_RADIUS + 5.0),
          new_holder_c.y + dir.y * (POSSESSION_RADIUS + 5.0)
        };
        body_set_centroid(old_holder->player_body, pushed_pos);
        vector_t current_pos = body_get_centroid(opponent_candidate->player_body);
        body_set_centroid(state->ball, opp_c);
        body_set_velocity(state->ball, VEC_ZERO);
        if (opponent_candidate->team == TEAM_ONE) {
          state->active_one = opponent_candidate;
      } else {
          state->active_two = opponent_candidate;
      }
        return;  
          }
    }

    vector_t holder_c = body_get_centroid(current->player_body);
    body_set_centroid(state->ball, holder_c);
    body_set_velocity(state->ball, VEC_ZERO);
    return;
  }

  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *p = list_get(state->team_players, i);
    if (!p) continue;

    vector_t pc = body_get_centroid(p->player_body);
    double  d  = distance_between(ball_c, pc);

    if (d < POSSESSION_RADIUS) {
        state->ball_holder = p;
        body_set_centroid(state->ball, pc);
        body_set_velocity(state->ball, VEC_ZERO);
        break; 
    }
}

  if (fabs(ball_v.x) > CATCHABLE_SPEED || fabs(ball_v.y) > CATCHABLE_SPEED) {
    return;
  }

  player_info_t *candidates[2] = { state->active_one, state->active_two };

  for (int k = 0; k < 2; k++) {
    player_info_t *p = candidates[k];
    if (!p) continue;
    vector_t pc = body_get_centroid(p->player_body);
    if (distance_between(ball_c, pc) < POSSESSION_RADIUS) {
      state->ball_holder = p;
      body_set_centroid(state->ball, pc);
      body_set_velocity(state->ball, VEC_ZERO);
      break;
    }
  }
}

static player_info_t *nearest_teammate_in_range(state_t *state, player_info_t *kicker){
  player_info_t *best = NULL;
  double best_d = PASS_SEARCH_RADIUS;          

  vector_t kc = body_get_centroid(kicker->player_body);

  for (size_t i = 0; i < list_size(state->team_players); i++) {
  player_info_t *cand = list_get(state->team_players, i);
  if (cand == kicker || cand->team != kicker->team) {
    continue;}

  double d = distance_between(kc,
  body_get_centroid(cand->player_body));

  if (d < best_d) {
  best_d = d;
  best   = cand;
  }
  }
  return best;                 
}

static void pass_ball(state_t *state)
{
    player_info_t *kicker = state->ball_holder;          
    player_info_t *target = nearest_teammate_in_range(state, kicker);

    if (!target) {
        kick_ball(state, PASS_SPEED, 0.0);
        return;
    }

    state->pass_target = target;     
    state->ball_holder = NULL; 

    vector_t kc = body_get_centroid(kicker->player_body);
    vector_t tc = body_get_centroid(target->player_body);

    vector_t dir = unit((vector_t){tc.x - kc.x, tc.y - kc.y});

    body_set_centroid(state->ball,
        (vector_t){kc.x + dir.x*POSSESSION_RADIUS,
                   kc.y + dir.y*POSSESSION_RADIUS});
    asset_make_sound_chunks(KICK_SOUND_PATH);

    body_set_velocity(state->ball,
    (vector_t){dir.x*PASS_SPEED, dir.y*PASS_SPEED});
    asset_make_audio(KICK_SOUND_PATH,1);
}

static void maybe_complete_pass(state_t *state)
{
    if (!state->pass_target) return;                 

    vector_t bc = body_get_centroid(state->ball);
    vector_t tc = body_get_centroid(state->pass_target->player_body);

    if (distance_between(bc, tc) < POSSESSION_RADIUS) {
        body_set_centroid(state->ball, tc);
        body_set_velocity(state->ball, VEC_ZERO);

        state->ball_holder = state->pass_target;    
        state->pass_target = NULL;                    
    }
}

static void shoot_ball(state_t *state)
{
    kick_ball(state, SHOOT_SPEED, 0.0);  
}

void handle_create_assets(state_t *state){
    asset_reset_asset_list();
    asset_make_image(SOCCER_FIELD_PATH, *sdl_get_rect(MIN.x, MIN.y + 50, MAX.x, MAX.y));
    asset_make_image_with_body(SOCCER_BALL, state->ball);
}

bool check_penalty_winner(state_t *state) {
  int rounds_done = state->penalty_round;    
  int score_one = state->score_one;
  int score_two = state->score_two;

  if (rounds_done < 6) {
    int kicks_one = (rounds_done + 1) / 2; 
    int kicks_two = rounds_done / 2; 
    int remain_one = 3 - kicks_one;
    int remain_two = 3 - kicks_two;

    int diff = score_one - score_two;
    if (diff > remain_two)  return true;
    if (-diff > remain_one) return true;

    return false;
  }

  if (rounds_done == 6) {
    if (score_one != score_two) {
      return true;
    }
    return false;
  }

  if (rounds_done > 6 && (rounds_done % 2 == 0)) {
    if (score_one != score_two) {
      return true;
    }
  }
  return false;
}

void pick_next_shooter(state_t *state) {
  size_t n = list_size(state->team_players);
  const double PENALTY_X = 500;
  const double TOTAL_HEIGHT = 300;
  const double TOP_Y = 250 - TOTAL_HEIGHT/2;
  const double SPACING = TOTAL_HEIGHT / (n - 1);

  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *info = list_get(state->team_players, i);
    vector_t p = body_get_centroid(info->player_body);
    p.x = PENALTY_X;
    p.y = TOP_Y + i * SPACING;
    body_set_centroid(info->player_body, p);
    body_set_velocity(info->player_body, VEC_ZERO);
  }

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

  player_info_t *shooter_info = list_get(state->team_players, state->shooter_index);
  body_t *shooter = shooter_info->player_body;

  body_set_centroid(shooter, (vector_t){ 130, 200 });
  body_set_velocity(shooter, VEC_ZERO);

  body_set_centroid(state->ball, (vector_t){ 130, 200 });
  body_set_velocity(state->ball, VEC_ZERO);

  if (shooter_info->team == TEAM_ONE)  state->active_one = shooter_info;
  else                                  state->active_two = shooter_info;

  state->ball_holder = shooter_info;
}

void setup_penalty_shootout(state_t *state) {
  size_t n = list_size(state->team_players);
  const double PENALTY_X = 500;

  const double TOTAL_HEIGHT = 300; 
  const double TOP_Y = 250 - TOTAL_HEIGHT/2;
  const double SPACING = TOTAL_HEIGHT / (n - 1);

  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *info = list_get(state->team_players, i);
    vector_t p = body_get_centroid(info->player_body);
    p.x = PENALTY_X;
    p.y = TOP_Y + i * SPACING;
    body_set_centroid(info->player_body, p);
    body_set_velocity(info->player_body, VEC_ZERO);
  }

  state->next_shooter_is_one = true;
  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *cand = list_get(state->team_players, i);
    if (cand->team == TEAM_ONE) {
      state->shooter_index = i;
      break;
    }
  }

  {
    player_info_t *shooter_info = list_get(state->team_players, state->shooter_index);
    body_t *shooter_body = shooter_info->player_body;

    body_set_centroid(shooter_body, (vector_t){ 130, 200 });
    body_set_velocity(shooter_body, VEC_ZERO);
  }

  body_set_centroid(state->ball, (vector_t){ 130, 200 });
  body_set_velocity(state->ball, VEC_ZERO);

  state->penalty_round     = 0;
  state->score_one = 0;
  state->score_two = 0;
}

static void place_corner_kick_for_team_two(state_t *state) {
  vector_t bc = body_get_centroid(state->ball);
  double corner_y = (bc.y < 250 ? 0 : 450);
  vector_t corner = { 50, corner_y };

  body_set_centroid(state->ball, corner);
  body_set_velocity(state->ball, VEC_ZERO);
  state->ball_holder = NULL;

  for (size_t i = 0; i < list_size(state->team_players); i++) {
      player_info_t *p = list_get(state->team_players, i);
      if (p->team == TEAM_TWO) {
          body_set_centroid(p->player_body, corner);
          body_set_velocity(p->player_body, VEC_ZERO);
          state->active_two = p; 
          break;
      }
  }

  int placed = 0;
  for (size_t i = 0; i < list_size(state->team_players) && placed < 2; i++) {
      player_info_t *p = list_get(state->team_players, i);
      if (p->team == TEAM_TWO && p != state->active_two) {
          double yy = 175 + placed * 75;
          body_set_centroid(p->player_body, (vector_t){ 100, yy });
          body_set_velocity(p->player_body, VEC_ZERO);
          placed++;
      }
  }
}

static void place_corner_kick_for_team_one(state_t *state) {
  vector_t bc = body_get_centroid(state->ball);
  double corner_y = (bc.y < 250 ? 0 : 450);
  vector_t corner = { 950, corner_y }; 

  body_set_centroid(state->ball, corner);
  body_set_velocity(state->ball, VEC_ZERO);
  state->ball_holder = NULL;

  for (size_t i = 0; i < list_size(state->team_players); i++) {
      player_info_t *p = list_get(state->team_players, i);
      if (p->team == TEAM_ONE) {
          body_set_centroid(p->player_body, corner);
          body_set_velocity(p->player_body, VEC_ZERO);
          state->active_one = p;
          break;
      }
  }

  int placed = 0;
  for (size_t i = 0; i < list_size(state->team_players) && placed < 2; i++) {
      player_info_t *p = list_get(state->team_players, i);
      if (p->team == TEAM_ONE && p != state->active_one) {
          double yy = 175 + placed * 75;
          body_set_centroid(p->player_body, (vector_t){ 850, yy });
          body_set_velocity(p->player_body, VEC_ZERO);
          placed++;
      }
  }
}

static void place_goal_kick_for_team_two(state_t *state) {
  vector_t pen = { 870, 200 };
  body_set_centroid(state->ball, pen);
  body_set_velocity(state->ball, VEC_ZERO);
  state->ball_holder = NULL;

  for (size_t i = 0; i < list_size(state->team_players); i++) {
      player_info_t *p = list_get(state->team_players, i);
      if (p->team == TEAM_TWO) {
          body_set_centroid(p->player_body, pen);
          body_set_velocity(p->player_body, VEC_ZERO);
          state->active_two = p;
          break;
      }
  }

  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *opp = list_get(state->team_players, i);
    if (opp->team == TEAM_ONE) {
        vector_t pcent = body_get_centroid(opp->player_body);
        if (pcent.x > pen.x) {
            pcent.x = pen.x - POSSESSION_RADIUS + 50;
            body_set_centroid(opp->player_body, pcent);
            body_set_velocity(opp->player_body, (vector_t){0, 0});
        }
    }
}
}

static void place_goal_kick_for_team_one(state_t *state) {
  vector_t pen = { 130, 200 };
  body_set_centroid(state->ball, pen);
  body_set_velocity(state->ball, VEC_ZERO);
  state->ball_holder = NULL;

  for (size_t i = 0; i < list_size(state->team_players); i++) {
      player_info_t *p = list_get(state->team_players, i);
      if (p->team == TEAM_ONE) {
          body_set_centroid(p->player_body, pen);
          body_set_velocity(p->player_body, VEC_ZERO);
          state->active_one = p;
          break;
      }
  }

  for (size_t i = 0; i < list_size(state->team_players); i++) {
    player_info_t *opp = list_get(state->team_players, i);
    if (opp->team == TEAM_TWO) {
        vector_t pcent = body_get_centroid(opp->player_body);
        if (pcent.x < pen.x) {
            pcent.x = pen.x + POSSESSION_RADIUS + 50;
            body_set_centroid(opp->player_body, pcent);
            body_set_velocity(opp->player_body, (vector_t){0, 0});
        }
    }
}
}
