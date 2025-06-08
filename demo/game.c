#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "asset.h"
#include "asset_cache.h"
#include "collision.h"
#include "forces.h"
#include "sdl_wrapper.h"
#include "vector.h"

// Constants
const color_t BLUE = (color_t){0, 0, 1};
const vector_t MIN = {0, 0};
const vector_t MAX = {1000, 500};

//Fonts
const char *FONT_PATH = "assets/Roboto-Regular.ttf";

const vector_t START_POS = {500, 30};
const vector_t RESET_POS = {500, 210};
const vector_t BASE_OBJ_VEL = {30, 0};
const double EXTRA_VEL_MULT = 10;
const double VEL_MULT_PROB = 0.2;

const double OUTER_RADIUS = 15;
const double INNER_RADIUS = 15;
const size_t PLAYER_HEIGHT = 30;
const vector_t PLAYER_WIDTH = {30, 70};
const vector_t PLAYER_SPACING = {100, 100};
const size_t PLAYERS_PER_ROW = 2;
const size_t BALL_NUM_POINTS = 20;

static const double POSSESSION_RADIUS = 22.0;
static const double PASS_SPEED  = 250; 
static const double SHOOT_SPEED = 450;
static const double CATCHABLE_SPEED   = 40.0; 
static const double PASS_SEARCH_RADIUS = 1000.0;
static double celebration_timer = 0.0;
static const double PENALTY_SUCCESS_RATE = 0.75;
const color_t PLAYER_COLOR = (color_t){0.2, 0.2, 0.3};
const color_t BALL_COLOR = (color_t){0.1, 0.9, 0.2};

// Team configuration constants
const int16_t H_STEP = 20;
const int16_t V_STEP = 40;
const size_t ROWS = 3;
const size_t NUM_PLAYERS = 6;
const size_t BODY_ASSETS = 2;
const size_t NUM_TEAMS = 3;

// Asset paths
const char *SOCCER_FIELD_PATH = "assets/soccer-field-307046_1280.png";
const char *SOCCER_BALL = "assets/soccer_ball.png";
const char *TEAM_ONE_SPRITE = "assets/players/opposite.png";
const char *TEAM_TWO_SPRITE = "assets/players/front_direction.png";
const char *GOAL_POST = "assets/field/goal_post_1.png";
const char *REF_IMG = "assets/ref-img.png";
const char *MAIN_BACKGROUND_PATH = "assets/main_background.png";


const char *team_roaster[NUM_TEAMS] = {
   "BEAVER BALLERS",
    "RLC",
    "SOPS",
};

const char *team_forward[NUM_TEAMS] = {
   "assets/players/beaver_sprite_forw.png",
   "assets/players/rlc_sprite_forw.png",
   "assets/players/front_direction.png",
   "assets/players/rlc_sprite_forw.png",
   "assets/players/beaver_sprite_forw.png",
};
const char *team_opponent[NUM_TEAMS] = {
   "assets/players/beaver_sprite_opp.png",
   "assets/players/rlc_sprite_opp.png",
   "assets/players/opposite.png",
   "assets/players/rlc_sprite_opp.png",
   "assets/players/beaver_sprite_opp.png",
};


// Game state enum
typedef enum {
  TEAM_SELECTION,
  LINE_UP,
  GAME_STARTED,
  GAME_OVER,
  PENALTIES
} game_state_t;


// Team ID enum
 typedef enum {
  TEAM_ONE,
  TEAM_TWO
} team_id_t;

static team_id_t scoring_team = TEAM_ONE;

// Player info struct
 typedef struct {
  body_t *player_body;  // Pointer to the player's body
  team_id_t team;       // Which team the player belongs to
  bool team_selected;
} player_info_t;

struct state {
  body_t *ball;
  body_t *referee;
  scene_t *scene;
  int16_t points;
  double time_elapsed;
  list_t *team_players;
  game_state_t stage;
  SDL_Texture *Message;
  SDL_Surface *surfaceMessage;
  SDL_Rect *Message_rect;
  bool team1_selected;
  bool team2_selected;
  size_t team1;
  size_t team2;
  double score_one;
  double score_two;

  bool game_over;
  bool is_printed;

  double free_kick_timer;

  player_info_t *active_one;
  player_info_t *active_two;
  player_info_t *ball_holder; 
  player_info_t *pass_target;

  team_id_t    last_touch;

  vector_t last_move;

  bool         in_penalties;     
  int          penalty_round;     
  int          penalty_score_one; 
  int          penalty_score_two; 
  bool         next_shooter_is_one; 
  size_t       shooter_index;    

  bool want_penalty_kick;
};



static double rand_double(double low, double high) {
    return (high - low) * rand() / RAND_MAX + low;
}

body_t *make_player(size_t w, size_t h, vector_t center) {
    list_t *shape = list_init(4, free);
    vector_t *v1 = malloc(sizeof(vector_t));
    *v1 = (vector_t){0, 0}; list_add(shape, v1);
    vector_t *v2 = malloc(sizeof(vector_t));
    *v2 = (vector_t){w, 0}; list_add(shape, v2);
    vector_t *v3 = malloc(sizeof(vector_t));
    *v3 = (vector_t){w, h}; list_add(shape, v3);
    vector_t *v4 = malloc(sizeof(vector_t));
    *v4 = (vector_t){0, h}; list_add(shape, v4);

    body_t *player = body_init(shape, 1, (color_t){0.2, 0.2, 0.3});
    body_set_centroid(player, center);
    return player;
}

body_t *make_ball(double outer_radius, double inner_radius, vector_t center) {
  center.y += inner_radius;
  list_t *c = list_init(BALL_NUM_POINTS, free);
  for (size_t i = 0; i < BALL_NUM_POINTS; i++) {
    double angle = 2 * M_PI * i / BALL_NUM_POINTS;
    vector_t *v = malloc(sizeof(*v));
    *v = (vector_t){center.x + inner_radius * cos(angle),
                    center.y + outer_radius * sin(angle)};
    list_add(c, v);
  }
  body_t *ball = body_init(c, 1, BALL_COLOR);
  return ball;
}

void create_team(scene_t *scene, list_t *team_list, team_id_t team, char *sprite_path) {
    int direction = (team == TEAM_ONE) ? 1 : -1;
    for (size_t i = 0; i < NUM_PLAYERS; i++) {
        double w = rand_double(PLAYER_WIDTH.x, PLAYER_WIDTH.y);
        size_t row = i / PLAYERS_PER_ROW;
        size_t col = i % PLAYERS_PER_ROW;
        double x = direction * (col * PLAYER_SPACING.x);
        double y = 150 + (PLAYER_SPACING.y * row);
        body_t *player = make_player(w, PLAYER_HEIGHT, (vector_t){x, y});
        scene_add_body(scene, player);
        asset_make_image_with_body(sprite_path, player);
        player_info_t *info = malloc(sizeof(player_info_t));
        info->player_body = player;
        info->team = team;
        list_add(team_list, info);
    }
}

void create_positions(state_t *state, double start_x, team_id_t team, bool is_kickoff_team){
  double initial_y     = 150.0;
  size_t idx           = 0;
  size_t center_count  = 0;

  for (size_t i = 0; i < list_size(state->team_players); i++) {
      player_info_t *info = list_get(state->team_players, i);
      if (info->team != team) continue;

      vector_t pos;
      // if this is the kicking team, first two should be in the center
      if (is_kickoff_team && center_count < 2) {
          const double center_x = 500.0;
          const double cy[2]    = {200, 180 };
          pos = (vector_t){ center_x, cy[center_count] };
          center_count++;
      } else {
          // everyone else lines up in their half
          size_t row = idx / PLAYERS_PER_ROW;
          size_t col = idx % PLAYERS_PER_ROW;
          pos.x = start_x + col * PLAYER_SPACING.x;
          pos.y = initial_y + row * PLAYER_SPACING.y;
          idx++;
      }

      body_set_centroid(info->player_body, pos);
      body_set_velocity(info->player_body, VEC_ZERO);
  }
}



body_t  *create_ref(scene_t *scene){
    body_t *ref = make_player(30,30, (vector_t){500, 100});
    scene_add_body(scene, ref);
    asset_make_image_with_body(REF_IMG,ref);
    return ref;
}

TTF_Font* load_font(int size) {
 return TTF_OpenFont(FONT_PATH, size);
}


// Team selection screen
void choose_team_screen(state_t *state) {
  // Create a semi-transparent background overlay
  SDL_Rect bg = *sdl_get_rect(0, 0, 1000, 500);
  SDL_SetRenderDrawColor(sdl_get_renderer(), 0, 48, 0, 200); // Dark green background
  SDL_RenderFillRect(sdl_get_renderer(), &bg);
  
  // Load fonts
  TTF_Font *title_font = load_font(36);
  TTF_Font *subtitle_font = load_font(24);
  TTF_Font *team_font = load_font(28);
  TTF_Font *instruction_font = load_font(16);
  
  // Colors
  SDL_Color white = {255, 255, 255};
  SDL_Color highlight = {255, 215, 0}; // Gold for highlights
  SDL_Color gray = {180, 180, 180};
  
  // Title
  SDL_Surface *title_surf = TTF_RenderText_Solid(title_font, "SOCCER CHAMPIONS", white);
  SDL_Texture *title_tex = sdl_get_text_texture(title_surf);
  sdl_render_image(title_tex, sdl_get_rect(300, 50, 400, 50));
  
  // Subtitle
  const char* subtitle = !state->team1_selected ? "Player 1: Select Your Team" : 
                        (!state->team2_selected ? "Player 2: Select Your Team" : "Ready to Play!");
  SDL_Surface *subtitle_surf = TTF_RenderText_Solid(subtitle_font, subtitle, highlight);
  SDL_Texture *subtitle_tex = sdl_get_text_texture(subtitle_surf);
  sdl_render_image(subtitle_tex, sdl_get_rect(300, 110, 400, 40));
  
  // Team options with selection indicators
  for (int i = 0; i < NUM_TEAMS; i++) {
      char team_text[64];
      sprintf(team_text, "[%d] %s", i+1, team_roaster[i]);
      
      // Check if this team is selected
      bool is_team1 = (state->team1_selected && state->team1 == i);
      bool is_team2 = (state->team2_selected && state->team2 == i);
      
      SDL_Color color = is_team1 ? highlight : (is_team2 ? highlight : gray);
      
      SDL_Surface *team_surf = TTF_RenderText_Solid(team_font, team_text, color);
      SDL_Texture *team_tex = sdl_get_text_texture(team_surf);
      sdl_render_image(team_tex, sdl_get_rect(350, 170 + i*60, 300, 40));
      
      SDL_FreeSurface(team_surf);
      SDL_DestroyTexture(team_tex);
  }
  
  // Display selected teams
  if (state->team1_selected) {
      char selected[64];
      sprintf(selected, "Player 1: %s", team_roaster[state->team1]);
      SDL_Surface *sel_surf = TTF_RenderText_Solid(instruction_font, selected, white);
      SDL_Texture *sel_tex = sdl_get_text_texture(sel_surf);
      sdl_render_image(sel_tex, sdl_get_rect(50, 400, 250, 30));
      SDL_FreeSurface(sel_surf);
      SDL_DestroyTexture(sel_tex);
  }
  
  if (state->team2_selected) {
      char selected[64];
      sprintf(selected, "Player 2: %s", team_roaster[state->team2]);
      SDL_Surface *sel_surf = TTF_RenderText_Solid(instruction_font, selected, white);
      SDL_Texture *sel_tex = sdl_get_text_texture(sel_surf);
      sdl_render_image(sel_tex, sdl_get_rect(700, 400, 250, 30));
      SDL_FreeSurface(sel_surf);
      SDL_DestroyTexture(sel_tex);
  }
  
  // Instructions at bottom
  SDL_Surface *instr1_surf = TTF_RenderText_Solid(instruction_font, 
      "Player 1: W,A,S,D to move, Z to pass, X to shoot", white);
  SDL_Surface *instr2_surf = TTF_RenderText_Solid(instruction_font,
      "Player 2: Arrow keys to move, M to pass, N to shoot", white);
  
  SDL_Texture *instr1_tex = sdl_get_text_texture(instr1_surf);
  SDL_Texture *instr2_tex = sdl_get_text_texture(instr2_surf);
  
  sdl_render_image(instr1_tex, sdl_get_rect(250, 350, 500, 30));
  sdl_render_image(instr2_tex, sdl_get_rect(250, 380, 500, 30));
  
  if (state->team1_selected && state->team2_selected) {
      SDL_Surface *cont_surf = TTF_RenderText_Solid(subtitle_font, "Press SPACE to Continue", highlight);
      SDL_Texture *cont_tex = sdl_get_text_texture(cont_surf);
      sdl_render_image(cont_tex, sdl_get_rect(350, 450, 300, 40));
      SDL_FreeSurface(cont_surf);
      SDL_DestroyTexture(cont_tex);
  }
  
  // Clean up
  SDL_FreeSurface(title_surf);
  SDL_FreeSurface(subtitle_surf);
  SDL_FreeSurface(instr1_surf);
  SDL_FreeSurface(instr2_surf);
  SDL_DestroyTexture(title_tex);
  SDL_DestroyTexture(subtitle_tex);
  SDL_DestroyTexture(instr1_tex);
  SDL_DestroyTexture(instr2_tex);
  TTF_CloseFont(title_font);
  TTF_CloseFont(subtitle_font);
  TTF_CloseFont(team_font);
  TTF_CloseFont(instruction_font);
}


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


/*
* Calculates distance between each player and ball.
*
**/
static double distance_between(vector_t player, vector_t ball) {
  vector_t dist = {player.x - ball.x, player.y - ball.y};
  return sqrt(dist.x * dist.x + dist.y * dist.y);
}

/*
* Updates which player is currently active
*
*/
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

static vector_t unit(vector_t v) {
  double n = sqrt(v.x*v.x + v.y*v.y);
  if (n < 0.001){
    return (vector_t){1,0};
  }
  else {
    return (vector_t){v.x/n, v.y/n};
  }
}

static void kick_ball(state_t *state, double speed) {
  if (!state->ball_holder) return;

  body_t *pbody = state->ball_holder->player_body;
  vector_t raw_v = body_get_velocity(pbody);
  vector_t dir;

  if (state->in_penalties) {
      // Penalty‐only: always shoot “to the left,” but tilt up/down if the holder was moving vertically
      double tilt = 0.0;
      if (raw_v.y >  0.001) tilt =  0.2;
      if (raw_v.y < -0.001) tilt = -0.2;
      double base_x = -1.0; 
      dir = unit((vector_t){ base_x, tilt });
  }
  else if (fabs(raw_v.x) > 0.001 || fabs(raw_v.y) > 0.001) {
      // If the ball_holder is currently moving, shoot in that direction exactly
      dir = unit(raw_v);
  }
  else {
      // 1) If they have a “last_move” from holding a key, use that:
      if (fabs(state->last_move.x) > 0.001 || fabs(state->last_move.y) > 0.001) {
          dir = unit(state->last_move);
      }
      // 2) Otherwise, default to “always shoot forward for your team”:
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

        body_set_centroid(state->ball, opp_c);
        body_set_velocity(state->ball, VEC_ZERO);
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
        kick_ball(state, PASS_SPEED);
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

    body_set_velocity(state->ball,
    (vector_t){dir.x*PASS_SPEED, dir.y*PASS_SPEED});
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
    kick_ball(state, SHOOT_SPEED);  
}



void wrap_edges(body_t *body) {
  vector_t centroid = body_get_centroid(body);
  vector_t velocity = body_get_velocity(body);
  if (centroid.x > MAX.x) {
    centroid.x = MAX.x;
    velocity.x = -velocity.x;
  } else if (centroid.x < MIN.x) {
    centroid.x = MIN.x;
    velocity.x = -velocity.x;
  } else if (centroid.y > MAX.y) {
    centroid.y = MAX.y;
    velocity.y = -velocity.y;
  } else if (centroid.y < MIN.y) {
    centroid.y = MIN.y;
    velocity.y = -velocity.y;
  }
  body_set_centroid(body, centroid);
  body_set_velocity(body, velocity);
}

void reset_user(body_t *body) { body_set_centroid(body, RESET_POS); }

void reset_user_handler(body_t *body1, body_t *body2, vector_t axis, void *aux,
                        double force_const) {
  reset_user(body1);
}

void create_ref_movement(state_t *state){
    if(state->referee == NULL || state->ball_holder == NULL){
      return;
    }
    body_t *b_holder = state->ball_holder->player_body;

    vector_t holder_c = body_get_centroid(b_holder);
    vector_t holder_v = body_get_velocity(b_holder);
    double h_speed = sqrt(holder_v.x * holder_v.x + holder_v.y * holder_v.y);
    if(h_speed == 0){
      return;
    }

    vector_t unit_v = (vector_t){holder_v.x / h_speed, holder_v.y / h_speed};
    double  behind_distance = 100.0;
    vector_t ref_to_ball = {
      holder_c.x - unit_v.x * behind_distance,
      holder_c.y - unit_v.y * behind_distance
    };
    // wrap_edges(state->referee);
    body_set_centroid(state->referee,ref_to_ball);
}

void team_linup(state_t *state){
  double spacing = 50.0;
  double y_coord = 190;
  size_t total = list_size(state->team_players);
  double needed_width = total * spacing;
  double x_coord = 500.0 - needed_width / 2.0;
  for(size_t i = 0; i < total; i++){
    player_info_t *info = list_get(state->team_players , i);
    double px = x_coord + i * spacing;
    vector_t center = {px, y_coord};
    body_set_centroid(info->player_body, center);
    body_set_velocity(info->player_body, VEC_ZERO);
  }
  body_set_centroid(state->ball,(vector_t){500,y_coord});
  vector_t ref_position = {500,y_coord - 30};
  body_set_centroid(state->referee,ref_position);
}

void handle_create_assets(state_t *state){
                asset_reset_asset_list();
                asset_make_image(SOCCER_FIELD_PATH, *sdl_get_rect(MIN.x, MIN.y + 50, MAX.x, MAX.y));
                asset_make_image_with_body(SOCCER_BALL, state->ball);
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

void render_game_over(state_t *state) {
  // Create a semi-transparent overlay
  SDL_Rect overlay = *sdl_get_rect(0, 0, 1000, 500);
  SDL_SetRenderDrawColor(sdl_get_renderer(), 0, 0, 0, 200); // Semi-transparent black
  SDL_RenderFillRect(sdl_get_renderer(), &overlay);
  
  TTF_Font *title_font = load_font(48);
  TTF_Font *result_font = load_font(36);
  TTF_Font *team_font = load_font(24);
  
  SDL_Color gold = {255, 215, 0};
  SDL_Color white = {255, 255, 255};
  SDL_Color silver = {192, 192, 192};
  
  // Game over title
  SDL_Surface *title_surf = TTF_RenderText_Solid(title_font, "GAME OVER", gold);
  SDL_Texture *title_tex = sdl_get_text_texture(title_surf);
  sdl_render_image(title_tex, sdl_get_rect(350, 100, 300, 60));
  
  // Final score
  char score_text[32];
  sprintf(score_text, "Final Score: %d - %d", (int)state->score_one, (int)state->score_two);
  SDL_Surface *score_surf = TTF_RenderText_Solid(result_font, score_text, white);
  SDL_Texture *score_tex = sdl_get_text_texture(score_surf);
  sdl_render_image(score_tex, sdl_get_rect(300, 180, 400, 50));
  
  // Winner announcement
  const char* result_text;
  SDL_Color result_color;
  
  if (state->score_one > state->score_two) {
      result_text = "Winner: ";
      result_color = gold;
      
      SDL_Surface *winner_surf = TTF_RenderText_Solid(team_font, result_text, result_color);
      SDL_Texture *winner_tex = sdl_get_text_texture(winner_surf);
      sdl_render_image(winner_tex, sdl_get_rect(350, 250, 100, 40));
      
      SDL_Surface *team_surf = TTF_RenderText_Solid(team_font, team_roaster[state->team1], white);
      SDL_Texture *team_tex = sdl_get_text_texture(team_surf);
      sdl_render_image(team_tex, sdl_get_rect(450, 250, 200, 40));
      
      SDL_FreeSurface(winner_surf);
      SDL_FreeSurface(team_surf);
      SDL_DestroyTexture(winner_tex);
      SDL_DestroyTexture(team_tex);
  } 
  else if (state->score_two > state->score_one) {
      result_text = "Winner: ";
      result_color = gold;
      
      SDL_Surface *winner_surf = TTF_RenderText_Solid(team_font, result_text, result_color);
      SDL_Texture *winner_tex = sdl_get_text_texture(winner_surf);
      sdl_render_image(winner_tex, sdl_get_rect(350, 250, 100, 40));
      
      SDL_Surface *team_surf = TTF_RenderText_Solid(team_font, team_roaster[state->team2], white);
      SDL_Texture *team_tex = sdl_get_text_texture(team_surf);
      sdl_render_image(team_tex, sdl_get_rect(450, 250, 200, 40));
      
      SDL_FreeSurface(winner_surf);
      SDL_FreeSurface(team_surf);
      SDL_DestroyTexture(winner_tex);
      SDL_DestroyTexture(team_tex);
  } 
  else {
      result_text = "It's a draw!";
      result_color = silver;
      
      SDL_Surface *draw_surf = TTF_RenderText_Solid(team_font, result_text, result_color);
      SDL_Texture *draw_tex = sdl_get_text_texture(draw_surf);
      sdl_render_image(draw_tex, sdl_get_rect(400, 250, 200, 40));
      
      if (state->in_penalties) {
          char penalty_text[64];
          sprintf(penalty_text, "Penalties: %d - %d", 
                  state->penalty_score_one, state->penalty_score_two);
          SDL_Surface *pen_surf = TTF_RenderText_Solid(team_font, penalty_text, white);
          SDL_Texture *pen_tex = sdl_get_text_texture(pen_surf);
          sdl_render_image(pen_tex, sdl_get_rect(350, 300, 300, 40));
          SDL_FreeSurface(pen_surf);
          SDL_DestroyTexture(pen_tex);
      }
      
      SDL_FreeSurface(draw_surf);
      SDL_DestroyTexture(draw_tex);
  }
  
  // Clean up
  SDL_FreeSurface(title_surf);
  SDL_FreeSurface(score_surf);
  SDL_DestroyTexture(title_tex);
  SDL_DestroyTexture(score_tex);
  TTF_CloseFont(title_font);
  TTF_CloseFont(result_font);
  TTF_CloseFont(team_font);
}

void show_goal_celebration(state_t *state, team_id_t scoring_team) {
  // Create a semi-transparent overlay
  SDL_Rect overlay = *sdl_get_rect(0, 0, 1000, 500);
  SDL_SetRenderDrawColor(sdl_get_renderer(), 0, 0, 0, 150);
  SDL_RenderFillRect(sdl_get_renderer(), &overlay);
  
  TTF_Font *goal_font = load_font(72);
  TTF_Font *team_font = load_font(36);
  
  SDL_Color gold = {255, 215, 0};
  SDL_Color white = {255, 255, 255};
  
  // GOAL! text
  SDL_Surface *goal_surf = TTF_RenderText_Solid(goal_font, "GOAL!", gold);
  SDL_Texture *goal_tex = sdl_get_text_texture(goal_surf);
  
  // Animate the GOAL! text (make it pulse/grow)
  static double scale = 1.0;
  static int direction = 1;
  scale += direction * 0.05;
  if (scale > 1.3) direction = -1;
  if (scale < 1.0) direction = 1;
  
  int width = 300 * scale;
  int height = 100 * scale;
  sdl_render_image(goal_tex, sdl_get_rect(500 - width/2, 200 - height/2, width, height));
  
  // Show which team scored
  const char* team_name = (scoring_team == TEAM_ONE) ? 
                         team_roaster[state->team1] : team_roaster[state->team2];
  
  SDL_Surface *team_surf = TTF_RenderText_Solid(team_font, team_name, white);
  SDL_Texture *team_tex = sdl_get_text_texture(team_surf);
  sdl_render_image(team_tex, sdl_get_rect(400, 280, 200, 50));
  
  // Show current score
  char score_text[32];
  sprintf(score_text, "%d - %d", (int)state->score_one, (int)state->score_two);
  SDL_Surface *score_surf = TTF_RenderText_Solid(team_font, score_text, white);
  SDL_Texture *score_tex = sdl_get_text_texture(score_surf);
  sdl_render_image(score_tex, sdl_get_rect(450, 340, 100, 50));
  
  // Clean up
  SDL_FreeSurface(goal_surf);
  SDL_FreeSurface(team_surf);
  SDL_FreeSurface(score_surf);
  SDL_DestroyTexture(goal_tex);
  SDL_DestroyTexture(team_tex);
  SDL_DestroyTexture(score_tex);
  TTF_CloseFont(goal_font);
  TTF_CloseFont(team_font);
}




bool check_penalty_winner(state_t *state) {
  int rounds_done = state->penalty_round;    
  int score_one   = state->penalty_score_one;
  int score_two   = state->penalty_score_two;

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
  state->penalty_score_one = 0;
  state->penalty_score_two = 0;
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


// Substitute a player
void sub_player(state_t *state, size_t idx, vector_t entry_pos, const char *sprite_path) {
  player_info_t *old_player = list_get(state->team_players, idx);
  body_t *old_body = old_player->player_body;
  vector_t old_centroid = body_get_centroid(old_body);
  vector_t exit_path = {old_centroid.x, MAX.y + 100};
  body_set_velocity(old_body, (vector_t){0, 100});
  body_set_centroid(old_body, exit_path);
  double w = rand_double(PLAYER_WIDTH.x, PLAYER_WIDTH.y);
  body_t *new_body = make_player(w, PLAYER_HEIGHT, old_centroid);
  scene_add_body(state->scene, new_body);
  asset_make_image_with_body(sprite_path, new_body);
  player_info_t *new_info = malloc(sizeof(player_info_t));
  new_info->player_body = new_body;
  new_info->team = old_player->team;
  new_info->team_selected = true;
  list_remove(state->team_players, idx);
  list_add(state->team_players, new_info);
  free(old_player);
}

// Get a random player from a team
size_t get_rand_player(state_t *state, team_id_t team) {
  size_t total = list_size(state->team_players);
  while (1) {
    size_t i = rand() % total;
    player_info_t *info = list_get(state->team_players, i);
    if (info->team == team) {
      return i;
    }
  }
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
    body_set_centroid(state->referee, (vector_t){500,100});
    create_positions(state, 150, state->team1, true);
    create_positions(state, 750, state->team2, false);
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
    if (team == TEAM_ONE) {
      if (key == 'z')      pass_ball(state);
      else if (key == 'x') shoot_ball(state);
    } else {
      if (key == 'm')      pass_ball(state);
      else if (key == 'n') shoot_ball(state);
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


void render_scoreboard(state_t *state) {
  // Create a semi-transparent overlay for the scoreboard
  SDL_Rect score_bg = *sdl_get_rect(400, 0, 200, 50);
  SDL_SetRenderDrawColor(sdl_get_renderer(), 0, 0, 0, 128); // Semi-transparent black
  SDL_RenderFillRect(sdl_get_renderer(), &score_bg);
  
  // Load fonts
  TTF_Font *timer_font = load_font(20);
  TTF_Font *score_font = load_font(32);
  TTF_Font *team_font = load_font(18);
  
  // Define colors
  SDL_Color white = {255, 255, 255};
  SDL_Color team1_color = {30, 144, 255}; // Blue
  SDL_Color team2_color = {220, 20, 60};  // Red
  
  // Render timer
  char timer_text[32];
  sprintf(timer_text, "%02d:%02d", (int)state->time_elapsed / 60, (int)state->time_elapsed % 60);
  SDL_Surface *timer_surf = TTF_RenderText_Solid(timer_font, timer_text, white);
  SDL_Texture *timer_tex = sdl_get_text_texture(timer_surf);
  sdl_render_image(timer_tex, sdl_get_rect(450, 5, 100, 30));
  
  // Render team names and scores
  char score_text[16];
  sprintf(score_text, "%d - %d", (int)state->score_one, (int)state->score_two);
  
  SDL_Surface *score_surf = TTF_RenderText_Solid(score_font, score_text, white);
  SDL_Texture *score_tex = sdl_get_text_texture(score_surf);
  sdl_render_image(score_tex, sdl_get_rect(450, 25, 100, 40));
  
  // Team names (shortened for display)
  SDL_Surface *team1_surf = TTF_RenderText_Solid(team_font, team_roaster[state->team1], team1_color);
  SDL_Surface *team2_surf = TTF_RenderText_Solid(team_font, team_roaster[state->team2], team2_color);
  
  SDL_Texture *team1_tex = sdl_get_text_texture(team1_surf);
  SDL_Texture *team2_tex = sdl_get_text_texture(team2_surf);
  
  sdl_render_image(team1_tex, sdl_get_rect(330, 30, 120, 25));
  sdl_render_image(team2_tex, sdl_get_rect(550, 30, 120, 25));
  
  // Clean up
  SDL_FreeSurface(timer_surf);
  SDL_FreeSurface(score_surf);
  SDL_FreeSurface(team1_surf);
  SDL_FreeSurface(team2_surf);
  SDL_DestroyTexture(timer_tex);
  SDL_DestroyTexture(score_tex);
  SDL_DestroyTexture(team1_tex);
  SDL_DestroyTexture(team2_tex);
  TTF_CloseFont(timer_font);
  TTF_CloseFont(score_font);
  TTF_CloseFont(team_font);
}


SDL_Texture *render_text(SDL_Surface *surfaceMessage, SDL_Rect *Message_rect) {
  SDL_Texture *Message = sdl_get_text_texture(surfaceMessage);

  Message_rect->x = 450;
  Message_rect->y = 0;
  Message_rect->w = 100;
  Message_rect->h = 50;

  return Message;
}

state_t *emscripten_init() {
  asset_cache_init();
  TTF_Init();
  sdl_init(MIN, MAX);
  state_t *state = malloc(sizeof(state_t));
  state->points = 0;
  srand(time(NULL));
  state->scene = scene_init();

  body_t *ball = make_ball(OUTER_RADIUS, INNER_RADIUS, VEC_ZERO);
  body_set_centroid(ball, RESET_POS);
  state->ball = ball;
  state->stage = TEAM_SELECTION;
  state->time_elapsed = 0;
  state->score_one = 0.0;
  state->score_two = 0.0;

  state->active_one = NULL;
  state->active_two = NULL;
  state->ball_holder = NULL;
  state->pass_target = NULL;
  state->referee = NULL;

  state->free_kick_timer = 0.0;

  state->is_printed = false;
  state->game_over=false;

  state->in_penalties       = false;
  state->penalty_round      = 0;
  state->penalty_score_one  = 0;
  state->penalty_score_two  = 0;
  state->next_shooter_is_one = true;
  state->shooter_index      = 0; 

  state->want_penalty_kick = false;

  state->last_move = (vector_t){0, 0};

  state->last_touch = TEAM_ONE;

  state->Message_rect = malloc(sizeof(SDL_Rect));

  scene_add_body(state->scene, ball);

  sdl_on_key((key_handler_t)on_key);
  return state;
}


bool emscripten_main(state_t *state) {
  sdl_clear();
  double dt = time_since_last_tick();
  if (state->stage == GAME_STARTED && !state->game_over) {
    state->time_elapsed += dt;
  }


  switch (state->stage) {
      case TEAM_SELECTION: {
          asset_reset_asset_list();
          choose_team_screen(state);

          list_t *assets = asset_get_asset_list();
          for (size_t i = 0; i < list_size(assets); i++) {
              asset_render(list_get(assets, i));
          }
          sdl_show();
          return false;
      }

       case LINE_UP:{
            list_t *assets = asset_get_asset_list();
            for (size_t i = 0; i < list_size(assets); i++) {
                asset_render(list_get(assets, i));
            }

            sdl_show();
            return false;
        }


      case GAME_STARTED: {
          if (!state->game_over) {
              // --- 1) Check for 20-second timeout ---
              if (state->time_elapsed >= 10.0) {
                  state->game_over = true;
                  state->stage = GAME_OVER;
                  // You could print final scores here if desired:
                  printf("Time's up! Final: %.0f – %.0f\n",
                         state->score_one, state->score_two);
                  return false;
              }

              // --- 2) During a free-kick timeout we skip physics but still draw ---
              if (state->free_kick_timer > 0.0) {
                  state->free_kick_timer -= dt;
                  if (state->free_kick_timer < 0.0) {
                      state->free_kick_timer = 0.0;
                  }

                  // Draw all bodies (players + ball):
                  list_t *body_assets = asset_get_asset_list();
                  for (size_t i = 0; i < list_size(body_assets); i++) {
                      asset_render(list_get(body_assets, i));
                  }

                  // Draw timer + scores at top
                  TTF_Font *Sans = TTF_OpenFont(FONT_PATH, 24);
                  SDL_Color black = {0, 0, 0};
                  char timer_text[64];
                  char score_one_text[64];
                  char score_two_text[64];

                  sprintf(timer_text, "Time: %.0f", state->time_elapsed);
                  sprintf(score_one_text, "%.0f", state->score_one);
                  sprintf(score_two_text, "%.0f", state->score_two);

                  state->surfaceMessage = TTF_RenderText_Solid(Sans, timer_text, black);
                  state->Message = render_text(state->surfaceMessage, state->Message_rect);
                  sdl_render_image(state->Message, state->Message_rect);

                  sdl_render_image(
                    render_text(
                      TTF_RenderText_Solid(Sans, score_one_text, black),
                      sdl_get_rect(250, 0, 50, 50)
                    ),
                    sdl_get_rect(250, 0, 50, 50)
                  );
                  sdl_render_image(
                    render_text(
                      TTF_RenderText_Solid(Sans, score_two_text, black),
                      sdl_get_rect(850, 0, 50, 50)
                    ),
                    sdl_get_rect(850, 0, 50, 50)
                  );

                  TTF_CloseFont(Sans);

                  {
                    TTF_Font *SansBig = TTF_OpenFont(FONT_PATH, 48);
                    SDL_Color red = {1, 0, 0};
                    SDL_Surface *freeSurf = TTF_RenderText_Solid(SansBig, "Free kick", red);
                    SDL_Rect freeRect = *sdl_get_rect(450, 200, 200, 60);
                    SDL_Texture *freeTex = sdl_get_text_texture(freeSurf);
                    sdl_render_image(freeTex, &freeRect);
                    SDL_FreeSurface(freeSurf);
                    SDL_DestroyTexture(freeTex);
                    TTF_CloseFont(SansBig);
                  }

                  sdl_show();
                  return false;
              }

              // --- 3) Normal play: update players/ball, draw bodies, advance physics ---
              update_active_players(state);
              maybe_grab_ball(state);
              maybe_complete_pass(state);
              if (state->ball_holder) {
                  body_set_centroid(
                    state->ball,
                    body_get_centroid(state->ball_holder->player_body)
                  );
              }

               create_ref_movement(state); 

               if (state->ball_holder) {
                vector_t holder_v  = body_get_velocity(state->ball_holder->player_body);
                double   holder_sp = sqrt(holder_v.x*holder_v.x + holder_v.y*holder_v.y);
            
                if (holder_sp > 1e-6) {
                    vector_t holder_c = body_get_centroid(state->ball_holder->player_body);
                    const double SLOW_SPEED = 20.0;
                    for (size_t i = 0; i < list_size(state->team_players); i++) {
                        player_info_t *p = list_get(state->team_players, i);
                        if (p->team == state->ball_holder->team && p != state->ball_holder) {
                            vector_t p_c = body_get_centroid(p->player_body);
                            vector_t delta = {
                              holder_c.x - p_c.x,
                              holder_c.y - p_c.y
                            };
                            double dist = sqrt(delta.x*delta.x + delta.y*delta.y);
                            if (dist > 1e-6) {
                                delta.x /= dist;
                                delta.y /= dist;
                            } else {
                                delta = (vector_t){0, 0};
                            }
                            body_set_velocity(p->player_body, (vector_t){
                              delta.x * SLOW_SPEED,
                              delta.y * SLOW_SPEED
                            });
                        }
                    }
                } else {
                    for (size_t i = 0; i < list_size(state->team_players); i++) {
                        player_info_t *p = list_get(state->team_players, i);
                        if (p->team == state->ball_holder->team && p != state->ball_holder) {
                            body_set_velocity(p->player_body, VEC_ZERO);
                        }
                    }
                }
            }
            

            list_t *body_assets = asset_get_asset_list();
            for (size_t i = 0; i < list_size(body_assets); i++) {
              asset_render(list_get(body_assets, i));
            }

              scene_tick(state->scene, dt);

              {
                vector_t bc = body_get_centroid(state->ball);
                vector_t bv = body_get_velocity(state->ball);
            
                if (bc.y <= MIN.y) {
                    bc.y = MIN.y;
                    bv.y = -bv.y;
                    body_set_centroid(state->ball, bc);
                    body_set_velocity(state->ball, bv);
                }
                else if (bc.y >= 450) {
                    bc.y = 450;
                    bv.y = -bv.y;
                    body_set_centroid(state->ball, bc);
                    body_set_velocity(state->ball, bv);
                }
            }

              {
                  vector_t bc = body_get_centroid(state->ball);

                  if (bc.x < 0) {
                      bool in_left_goal = (bc.y > 180 && bc.y < 240);
                      if (in_left_goal) {
                          state->score_two += 1;
                          printf("GOAL! Team Two now %.0f – %.0f\n",
                                 state->score_one, state->score_two);
                                 celebration_timer = 3.0;
                                 scoring_team = TEAM_TWO;
                                 // Reset all players to their starting positions
                                 bool one_kicks = (scoring_team == TEAM_TWO);
                                  bool two_kicks = (scoring_team == TEAM_ONE);
                                  create_positions(state, 150, TEAM_ONE, one_kicks);
                                  create_positions(state, 750, TEAM_TWO, two_kicks);
                                            
                          // Reset ball to center
                          body_set_centroid(state->ball, (vector_t){500, 190});
                          body_set_velocity(state->ball, (vector_t){0, 0});
                          state->ball_holder = NULL;
                      } else {
                          if (state->last_touch == TEAM_ONE) {
                              place_corner_kick_for_team_two(state);
                          } else {
                              place_goal_kick_for_team_one(state);
                          }
                      }
                  }
                  // Right edge
                  else if (bc.x > 1000) {
                      bool in_right_goal = (bc.y > 180 && bc.y < 240);
                      if (in_right_goal) {
                          state->score_one += 1;
                          printf("GOAL! Team One now %.0f – %.0f\n",
                                 state->score_one, state->score_two);
                          // Reset ball to center
                          celebration_timer = 3.0; // Show for 3 seconds
                          scoring_team = TEAM_ONE;
                          // Reset all players to their starting positions
                          bool one_kicks = (scoring_team == TEAM_TWO);
                          bool two_kicks = (scoring_team == TEAM_ONE);
                          create_positions(state, 150, TEAM_ONE, one_kicks);
                          create_positions(state, 750, TEAM_TWO, two_kicks);
                          body_set_centroid(state->ball, (vector_t){500, 190});
                          body_set_velocity(state->ball, (vector_t){0, 0});
                          state->ball_holder = NULL;
                      } else {
                          if (state->last_touch == TEAM_TWO) {
                              place_corner_kick_for_team_one(state);
                          } else {
                              place_goal_kick_for_team_two(state);
                          }
                      }
                  }
                  render_scoreboard(state);
                  if (celebration_timer > 0) {
                    celebration_timer -= dt;
                    show_goal_celebration(state, scoring_team);
                }
                sdl_show();
  
              }

            //   // --- 5) Draw timer + scores each frame ---
            //   TTF_Font *Sans2 = TTF_OpenFont(FONT_PATH, 24);
            //   SDL_Color black2 = {0, 0, 0};
            //   char timer_text2[64];
            //   char score_one_text2[64];
            //   char score_two_text2[64];

            //   sprintf(timer_text2, "Time: %.0f", state->time_elapsed);
            //   sprintf(score_one_text2, "%.0f", state->score_one);
            //   sprintf(score_two_text2, "%.0f", state->score_two);

            //   // Draw timer
            //   SDL_Surface *surfTimer = TTF_RenderText_Solid(Sans2, timer_text2, black2);
            //   SDL_Texture *texTimer = render_text(surfTimer, state->Message_rect);
            //   sdl_render_image(texTimer, state->Message_rect);

            //   // Draw scores
            //   sdl_render_image(
            //     render_text(
            //       TTF_RenderText_Solid(Sans2, score_one_text2, black2),
            //       sdl_get_rect(250, 0, 50, 50)
            //     ),
            //     sdl_get_rect(250, 0, 50, 50)
            //   );
            //   sdl_render_image(
            //     render_text(
            //       TTF_RenderText_Solid(Sans2, score_two_text2, black2),
            //       sdl_get_rect(850, 0, 50, 50)
            //     ),
            //     sdl_get_rect(850, 0, 50, 50)
            //   );

            //   if (celebration_timer > 0) {
            //     celebration_timer -= dt;
            //     show_goal_celebration(state, scoring_team);
            // }


            //   sdl_show();
            return false;
              
          }
          
      }

      case GAME_OVER: {
        list_t *body_assets = asset_get_asset_list();
        for (size_t i = 0; i < list_size(body_assets); i++) {
            asset_render(list_get(body_assets, i));
        }
        
        // Then render the game over screen
        render_game_over(state);

          if (!state->is_printed) {
              printf("Score one: %.0f\n", state->score_one);
              printf("Score two: %.0f\n", state->score_two);
              state->is_printed = true;
          }
          if (state->score_one == state->score_two && !state->in_penalties) {
              state->stage = PENALTIES;
              state->in_penalties = true;
              setup_penalty_shootout(state);
              return false;
          }
          sdl_show();
          return true;
      }

      case PENALTIES: {
          list_t *body_assets = asset_get_asset_list();
          for (size_t i = 0; i < list_size(body_assets); i++) {
              asset_render(list_get(body_assets, i));
          }

          {
              TTF_Font *Sans3 = TTF_OpenFont(FONT_PATH, 24);
              SDL_Color black3 = {0, 0, 0};
              char text[64];
              sprintf(text, "PEN: %d - %d",
                      state->penalty_score_one, state->penalty_score_two);
              SDL_Surface *surf = TTF_RenderText_Solid(Sans3, text, black3);
              SDL_Texture *tex = render_text(surf, state->Message_rect);
              sdl_render_image(tex, state->Message_rect);
          }

          vector_t v = body_get_velocity(state->ball);
          if (fabs(v.x) < 1e-3 && fabs(v.y) < 1e-3) {
              if (state->want_penalty_kick) {
                  double r = rand_double(0.0, 1.0);
                  bool scored = (r < PENALTY_SUCCESS_RATE);
                  if (scored) {
                    // normal kick toward goal
                    kick_ball(state, SHOOT_SPEED);
                  } else {
                    // simulate a miss: kick wide/off‐target
                    // choose a random vertical offset to miss high or low
                    double tilt = (rand_double(-1.0, 1.0) > 0 ?  0.5 : -0.5);
                    // always shoot forward for the shooter’s direction:
                    vector_t dir = (state->next_shooter_is_one
                                     ? unit((vector_t){ 1.0, tilt })
                                     : unit((vector_t){-1.0, tilt }));
                    body_set_velocity(state->ball, (vector_t){ dir.x * SHOOT_SPEED,
                                                               dir.y * SHOOT_SPEED });
                    // drop the ball somewhere “wide” so it never crosses the goal line
                    vector_t bc = body_get_centroid(state->ball);
                    bc.y += tilt * 70.0;
                    body_set_centroid(state->ball, bc);
                  }
                  state->want_penalty_kick = false;
              }
          } else {
              scene_tick(state->scene, dt);
              vector_t bc = body_get_centroid(state->ball);
              if (bc.x < 20) {
                  if (bc.y > 0 && bc.y < 500) {
                      if (state->next_shooter_is_one) {
                          state->penalty_score_one++;
                      } else {
                          state->penalty_score_two++;
                      }
                  }
                  state->penalty_round++;
                  bool done = check_penalty_winner(state);
                  if (done) {
                      state->in_penalties = false;
                      state->stage = GAME_OVER;
                      state->is_printed = false;
                      return false;
                  }
                  state->next_shooter_is_one = !state->next_shooter_is_one;
                  pick_next_shooter(state);
              }
          }
          sdl_show();
          return false;
      }
  }

  return false;
}







void emscripten_free(state_t *state) {
  list_free(asset_get_asset_list());
  list_free(state->team_players);
  scene_free(state->scene);
  SDL_FreeSurface(state->surfaceMessage);
  SDL_DestroyTexture(state->Message);
  free(state->Message_rect);
  asset_cache_destroy();
  free(state);
}
