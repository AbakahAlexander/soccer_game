#include <math.h>
#include <stdlib.h>
#include <assert.h>

// Constants for physics behavior
static const double TOP_MARGIN = 50.0;
static const double BOTTOM_MARGIN = 20.0;
static const double REF_FOLLOW_DISTANCE = 100.0;
static const double MIN_SPEED_THRESHOLD = 1e-6;

// Constrains a body to stay within the game boundaries by bouncing off edges
static void wrap_edges(body_t *body) {
    assert(body != NULL);
    
    vector_t centroid = body_get_centroid(body);
    vector_t velocity = body_get_velocity(body);
    
    // Check horizontal boundaries
    if (centroid.x > MAX.x) {
        centroid.x = MAX.x;
        velocity.x = -velocity.x;
    } else if (centroid.x < MIN.x) {
        centroid.x = MIN.x;
        velocity.x = -velocity.x;
    } 
    
    // Check vertical boundaries
    else if (centroid.y > MAX.y - TOP_MARGIN) {
        centroid.y = MAX.y - TOP_MARGIN;
        velocity.y = -velocity.y;
    } else if (centroid.y < MIN.y + BOTTOM_MARGIN) {
        centroid.y = MIN.y + BOTTOM_MARGIN;
        velocity.y = -velocity.y;
    }
    
    body_set_centroid(body, centroid);
    body_set_velocity(body, velocity);
}

// Positions the referee to follow behind the player who has the ball
static void create_ref_movement(state_t *state) {
    assert(state != NULL);
    
    if (state->referee == NULL || state->ball_holder == NULL) {
        return;
    }
    
    body_t *b_holder = state->ball_holder->player_body;
    assert(b_holder != NULL);

    vector_t holder_c = body_get_centroid(b_holder);
    vector_t holder_v = body_get_velocity(b_holder);
    double h_speed = vec_get_length(holder_v);
    
    if (h_speed < MIN_SPEED_THRESHOLD) {
        return;
    }

    // Calculate unit vector in the direction of movement
    vector_t unit_v = {
        holder_v.x / h_speed,
        holder_v.y / h_speed
    };
    
    // Position referee behind the player
    vector_t ref_to_ball = {
        holder_c.x - unit_v.x * REF_FOLLOW_DISTANCE,
        holder_c.y - unit_v.y * REF_FOLLOW_DISTANCE
    };
    
    body_set_centroid(state->referee, ref_to_ball);
}
