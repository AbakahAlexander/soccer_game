#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "asset.h"
#include "sdl_wrapper.h"
// constants
const size_t PLAYERS_PER_ROW = 2;
const size_t BALL_NUM_POINTS = 20;
const vector_t PLAYER_SPACING = {100, 100};
const double OUTER_RADIUS = 15;
const double INNER_RADIUS = 15;
const size_t PLAYER_HEIGHT = 30;
const vector_t PLAYER_WIDTH = {30, 70};
const color_t BALL_COLOR = (color_t){0.1, 0.9, 0.2};

// Function declarations
static double rand_double(double low, double high);
static bool add_vertex_to_shape(list_t *shape, double x, double y) {
    // Allocate memory for a new vertex
    vector_t *vertex = malloc(sizeof(vector_t));
    if (vertex == NULL) {
        // Memory allocation failed
        return false;
    }
    
    // Set the coordinates and add to the shape list
    *vertex = (vector_t){x, y};
    list_add(shape, vertex);
    return true;
}
static list_t *create_rectangle(double width, double height) {
    // Initialize a list to hold 4 vertices
    list_t *shape = list_init(4, free);
    
    // Add the four corners of the rectangle
    if (!add_vertex_to_shape(shape, 0, 0) ||          // Bottom-left
        !add_vertex_to_shape(shape, width, 0) ||      // Bottom-right
        !add_vertex_to_shape(shape, width, height) || // Top-right
        !add_vertex_to_shape(shape, 0, height)) {     // Top-left
        
        // If any vertex allocation failed, clean up and return NULL
        list_free(shape);
        return NULL;
    }
    
    return shape;
}
body_t *make_player(size_t w, size_t h, vector_t center) {
    // Create a rectangular shape for the player
    list_t *shape = create_rectangle(w, h);
    if (shape == NULL) {
        fprintf(stderr, "Failed to create player shape\n");
        return NULL;
    }

    // Create a body with the shape and a dark gray color
    body_t *player = body_init(shape, 1, (color_t){0.2, 0.2, 0.3});
    
    // Position the player at the specified center
    body_set_centroid(player, center);
    return player;
}
// Create a ball
body_t *make_ball(double outer_radius, double inner_radius, vector_t center) {
    // Adjust center position to account for radius
    center.y += inner_radius;
    
    // Create a list to hold the vertices of the ball
    list_t *ball_shape = list_init(BALL_NUM_POINTS, free);
    
    // Generate vertices in a circle around the center
    for (size_t i = 0; i < BALL_NUM_POINTS; i++) {
        // Calculate angle for this vertex (evenly distributed around 360 degrees)
        double angle = 2 * M_PI * i / BALL_NUM_POINTS;
        
        // Calculate position using parametric equation of an ellipse
        if (!add_vertex_to_shape(
                ball_shape,
                center.x + inner_radius * cos(angle),  // x coordinate
                center.y + outer_radius * sin(angle)   // y coordinate
            )) {
            // If vertex creation failed, clean up and return NULL
            list_free(ball_shape);
            return NULL;
        }
    }
    
    // Initialize a body with the ball shape and color
    body_t *ball = body_init(ball_shape, 1, BALL_COLOR);
    return ball;
}
static body_t *create_player_with_sprite(scene_t *scene, double width, double height, 
                                        vector_t position, const char *sprite_path) {
    // Create the player body
    body_t *player = make_player(width, height, position);
    if (player == NULL) {
        return NULL;
    }
    
    // Add the player to the scene
    scene_add_body(scene, player);
    
    // Attach the sprite image to the player
    asset_make_image_with_body(sprite_path, player);
    
    return player;
}
void create_team(scene_t *scene, list_t *team_list, team_id_t team, const char *sprite_path) {
    // Determine direction based on team (team one faces right, team two faces left)
    int direction = (team == TEAM_ONE) ? 1 : -1;
    
    // Create the specified number of players
    for (size_t i = 0; i < NUM_PLAYERS; i++) {
        // Calculate player position based on row and column
        size_t row = i / PLAYERS_PER_ROW;
        size_t col = i % PLAYERS_PER_ROW;
        double x = direction * (col * PLAYER_SPACING.x);
        double y = 150 + (PLAYER_SPACING.y * row);
        
        // Randomize player width for variety
        double width = rand_double(PLAYER_WIDTH.x, PLAYER_WIDTH.y);
        
        // Create the player with sprite
        body_t *player = create_player_with_sprite(
            scene, 
            width, 
            PLAYER_HEIGHT, 
            (vector_t){x, y}, 
            sprite_path
        );
        
        if (player == NULL) {
            fprintf(stderr, "Error: Failed to create player %zu for team %d\n", i, team);
            continue;
        }
        
        // Create and store player info
        player_info_t *info = malloc(sizeof(player_info_t));
        if (info == NULL) {
            fprintf(stderr, "Error: Failed to allocate player info\n");
            continue;
        }
        
        // Set up player info and add to team list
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

void sub_player(state_t *state, size_t idx, vector_t entry_pos, const char *sprite_path) {
    // Validate player index
    if (idx >= list_size(state->team_players)) {
        fprintf(stderr, "Error: Player index %zu out of bounds\n", idx);
        return;
    }
    
    player_info_t *old_player = list_get(state->team_players, idx);
    if (old_player == NULL) {
        return;
    }
    
    // Get the old player's body and position
    body_t *old_body = old_player->player_body;
    vector_t pos = body_get_centroid(old_body);
    
    // Calculate position for the new player (slightly offset)
    vector_t new_pos = {.x = pos.x + 10, .y = pos.y + 10};
    
    // Remove the old player's body from the scene
    size_t num_bodies = scene_bodies(state->scene);
    for (size_t i = 0; i < num_bodies; i++) {
        body_t *scene_body = scene_get_body(state->scene, i);
        if (scene_body == old_body) {
            scene_remove_body(state->scene, i);
            break;
        }
    }
    
    // Generate random width for the new player
    double width = rand_double(PLAYER_WIDTH.x, PLAYER_WIDTH.y);
    
    // Create new player with sprite
    body_t *new_body = create_player_with_sprite(
        state->scene,
        width,
        PLAYER_HEIGHT,
        new_pos,
        sprite_path
    );
    
    if (new_body == NULL) {
        fprintf(stderr, "Error: Failed to create substitute player\n");
        return;
    }
    
    // Update player info with new body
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
