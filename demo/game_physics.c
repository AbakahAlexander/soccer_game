#include <math.h>
#include <stdlib.h>

static double distance_between(vector_t player, vector_t ball) {
  vector_t dist = {player.x - ball.x, player.y - ball.y};
  return sqrt(dist.x * dist.x + dist.y * dist.y);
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

void wrap_edges(body_t *body) {
  vector_t centroid = body_get_centroid(body);
  vector_t velocity = body_get_velocity(body);
  if (centroid.x > MAX.x) {
    centroid.x = MAX.x;
    velocity.x = -velocity.x;
  } else if (centroid.x < MIN.x) {
    centroid.x = MIN.x;
    velocity.x = -velocity.x;
  } else if (centroid.y > MAX.y - 50) {
    centroid.y = MAX.y - 50;
    velocity.y = -velocity.y;
  } else if (centroid.y < MIN.y + 20) {
    centroid.y = MIN.y + 20;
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
    body_set_centroid(state->referee,ref_to_ball);
}
