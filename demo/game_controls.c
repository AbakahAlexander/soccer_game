#include <stdio.h>
#include <math.h>
#include "sdl_wrapper.h"
#include "asset.h"

void handle_team_controls(char key, key_event_type_t type, state_t *state) {
  player_info_t *target = NULL;
  if (key == 'a' || key == 'd' || key == 'w' || key == 's') {
      target = state->active_one;
  } else if (key == LEFT_ARROW || key == RIGHT_ARROW ||
             key == UP_ARROW   || key == DOWN_ARROW) {
      target = state->active_two;
  } else {
      return;
  }
  if (!target) return;

  vector_t player_vel = body_get_velocity(target->player_body);

  if (type == KEY_PRESSED) {
      switch (key) {
          case 'a':
              player_vel.x = -100;
              state->last_move = (vector_t){-1, 0};
              break;
          case 'd':
              player_vel.x =  100;
              state->last_move = (vector_t){ 1, 0};
              break;
          case 'w':
              player_vel.y =  100;
              state->last_move = (vector_t){ 0, 1};
              break;
          case 's':
              player_vel.y = -100;
              state->last_move = (vector_t){ 0,-1};
              break;

          case LEFT_ARROW:
              player_vel.x = -100;
              state->last_move = (vector_t){-1, 0};
              break;
          case RIGHT_ARROW:
              player_vel.x =  100;
              state->last_move = (vector_t){ 1, 0};
              break;
          case UP_ARROW:
              player_vel.y =  100;
              state->last_move = (vector_t){ 0, 1};
              break;
          case DOWN_ARROW:
              player_vel.y = -100;
              state->last_move = (vector_t){ 0,-1};
              break;
      }
  }
  else if (type == KEY_RELEASED) {
      switch (key) {
          case 'a':
          case 'd':
          case LEFT_ARROW:
          case RIGHT_ARROW:
              player_vel.x = 0;
              break;
          case 'w':
          case 's':
          case UP_ARROW:
          case DOWN_ARROW:
              player_vel.y = 0;
              break;
      }
  }

  body_set_velocity(target->player_body, player_vel);
}

void handle_team_selection_key(state_t *state, char key, key_event_type_t type){
    if(state->stage == TEAM_SELECTION && type == KEY_PRESSED){
        if(!state->team1_selected){
            if(key >= '1' && key <= '5'){
                size_t selected = key - '1';
                state->team1 = selected;
                state->team1_selected = true;
            }
        }else if(!state->team2_selected){
             if(key >= '1' && key <= '5'){
                size_t selected = key - '1';
                state->team2 = selected;
                state->team2_selected = true;
            }
        }else if(key == SPACE_BAR){
            if(state->team1_selected && state->team2_selected){
                state->stage = LINE_UP;
                handle_create_assets(state);
                state->referee = create_ref(state->scene);
                state->team_players = list_init(NUM_PLAYERS * 2, free);
                create_team(state->scene, state->team_players, TEAM_ONE, team_forward[state->team1]);
                create_team(state->scene, state->team_players, TEAM_TWO,team_opponent[state->team2]);
                team_linup(state);
            }
        }
    }
    return;
}

void on_key(char key, key_event_type_t type, double held_time, state_t *state) {
  if (state->free_kick_timer > 0.0) {
    return;
  }

  if (state->stage == TEAM_SELECTION) {
    handle_team_selection_key(state, key, type);
    return;
  }
  if (state->stage == LINE_UP && type == KEY_PRESSED && key == '\r') {
     state->stage = GAME_STARTED;
     asset_make_audio(FANS_SOUND_PATH,-1);
    body_set_centroid(state->referee, (vector_t){500,100});
    create_positions(state, 150, TEAM_ONE, true);
    create_positions(state, 750, TEAM_TWO, false);
    return;
  }

  if (type == KEY_PRESSED || type == KEY_RELEASED) {
    handle_team_controls(key, type, state);
  }

  if (state->stage == GAME_STARTED && type == KEY_PRESSED) {
    if (!state->ball_holder) {
      return;
    }
    team_id_t team = state->ball_holder->team;
    size_t index = get_rand_player(state, team);
    vector_t entry = {50, 250};
    
    if (team == TEAM_ONE) {
      if (key == 'z') pass_ball(state);
      else if (key == 'x') shoot_ball(state);
      else if(key == 'q') sub_player(state, index, entry, team_forward[state->team1]);
    } else {
      if (key == 'm')      pass_ball(state);
      else if (key == 'n') shoot_ball(state);
      else if (key == 'b') sub_player(state, index, entry, team_opponent[state->team2]);
    }
    return;
  }

  if (state->stage == PENALTIES && type == KEY_PRESSED) {
    if (state->next_shooter_is_one && key == 'x') {
      state->want_penalty_kick = true;
    } else if (!state->next_shooter_is_one && key == 'n') {
      state->want_penalty_kick = true;
    }
    return;
  }
}
