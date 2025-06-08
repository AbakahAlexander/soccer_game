#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "asset.h"
#include "sdl_wrapper.h"

// Function declarations
static double rand_double(double low, double high);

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

// Create a ball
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

void create_team(scene_t *scene, list_t *team_list, team_id_t team, const char *sprite_path) {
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

body_t *create_ref(scene_t *scene){
    body_t *ref = make_player(30,30, (vector_t){500, 100});
    scene_add_body(scene, ref);
    asset_make_image_with_body(REF_IMG,ref);
    return ref;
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

void sub_player(state_t *state, size_t idx, vector_t entry_pos, const char *sprite_path){
  player_info_t *old_player = list_get(state->team_players, idx);
    if (old_player == NULL) {
        return;
    }
    
    body_t *old_body = old_player->player_body;
    vector_t pos = body_get_centroid(old_body);
    vector_t new_pos = {.x = pos.x + 10, .y = pos.y + 10};
    size_t num_bodies = scene_bodies(state->scene);
    for (size_t i = 0; i < num_bodies; i++) {
        body_t *scene_body = scene_get_body(state->scene, i);
        if (scene_body == old_body) {
            scene_remove_body(state->scene, i);
            break;
        }
    }
    
    double w = rand_double(PLAYER_WIDTH.x, PLAYER_WIDTH.y);
    body_t *new_body = make_player(w, PLAYER_HEIGHT, new_pos);
    scene_add_body(state->scene, new_body);
    asset_make_image_with_body(sprite_path, new_body);
    
    old_player->player_body = new_body;
    old_player->team_selected = true;
}

size_t get_rand_player(state_t *state, team_id_t team){
  size_t total = list_size(state->team_players);
  while(1){
    size_t i = rand() % total;
    player_info_t *info = list_get(state->team_players, i);
    if(info->team == team){
      return i;
    }
  }
}
