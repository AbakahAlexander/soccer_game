#include "collision.h"
#include "body.h"

#include <assert.h>
#include <math.h>
#include <stdlib.h>



/**
 * Returns a list of vectors representing the edges of a shape.
 *
 * @param shape the list of vectors representing the vertices of a shape
 * @return a list of vectors representing the edges of the shape
 */
static list_t *get_edges(list_t *shape) {
  list_t *edges = list_init(list_size(shape), free);

  for (size_t i = 0; i < list_size(shape); i++) {
    vector_t *vec = malloc(sizeof(vector_t));
    assert(vec);
    *vec =
        vec_subtract(*(vector_t *)list_get(shape, i % list_size(shape)),
                     *(vector_t *)list_get(shape, (i + 1) % list_size(shape)));
    list_add(edges, vec);
  }

  return edges;
}

/**
 * Returns a vector containing the maximum and minimum length projections given
 * a unit axis and shape.
 *
 * @param shape the list of vectors representing the vertices of a shape
 * @param unit_axis the unit axis to project eeach vertex on
 * @return a vector in the form (max, min) where `max` is the maximum projection
 * length and `min` is the minimum projection length.
 */
static vector_t get_max_min_projections(list_t *shape, vector_t unit_axis) {
  // TODO: copy and paste your implementation from last week!
  vector_t min_max_proj = (vector_t){.x = -__DBL_MAX__, .y = __DBL_MAX__};
  size_t list_length = list_size(shape);

  for (size_t i = 0; i < list_length; i++) {
    vector_t *each_vector = list_get(shape, i);
    double vect_proj = vec_dot(unit_axis, *each_vector);

    if (vect_proj > min_max_proj.x) {
      min_max_proj.x = vect_proj;
    }
    if (vect_proj < min_max_proj.y) {
      min_max_proj.y = vect_proj;
    }
  }

  return min_max_proj;
}

/**
* Returns the minimum between two values
* @param a the first number
* @param b the second number
* @return the minimum 
*/
double min(double a, double b) {
  if (a < b){
    return a;
  }
  return b;
}

/**
* Returns the maximum between two values
* @param a the first number
* @param b the second number
* @return the maximum 
*/
double max(double a,double b) {
  if (a > b){
    return a;
  }
  return b;
}

/**
 * Determines whether two convex polygons intersect.
 * The polygons are given as lists of vertices in counterclockwise order.
 * There is an edge between each pair of consecutive vertices,
 * and one between the first vertex and the last vertex.
 *
 * @param shape1 the first shape
 * @param shape2 the second shape
 * @return whether the shapes are colliding
 */
static collision_info_t compare_collision(list_t *shape1, list_t *shape2,
                                          double *min_overlap) {
  // TODO: copy and paste your implementation from last week here and make the
  // changes specified in the guide!
  list_t *edges1 = get_edges(shape1);
  collision_info_t *info = malloc(sizeof(collision_info_t));

  for (size_t i = 0; i < list_size(edges1); i++) {
    vector_t *each_vector = list_get(edges1, i);
    vector_t point_of_proj = {.x = -(*each_vector).y, .y = (*each_vector).x};

    double len = vec_get_length(point_of_proj);

    vector_t unit_vec = vec_multiply((1.0 / len), point_of_proj);

    vector_t min_max_one = get_max_min_projections(shape1, unit_vec);
    vector_t min_max_two = get_max_min_projections(shape2, unit_vec);
    

    if (!(min_max_one.y <= min_max_two.x && min_max_one.x >= min_max_two.y)) {
      list_free(edges1);
      info->collided = false;
      info->axis = (vector_t){.x=0, .y=0};
      return *info;
    }

    double new_overlap = min(min_max_one.y, min_max_two.y) -  max(min_max_two.x, min_max_one.x);
    if ( new_overlap < *min_overlap){
      *min_overlap = new_overlap;
      info->axis = unit_vec;
    }
  }

  list_free(edges1);
  info->collided = true;
  
  return *info;
}

collision_info_t find_collision(body_t *body1, body_t *body2) {
  list_t *shape1 = body_get_shape(body1);
  list_t *shape2 = body_get_shape(body2);

  double c1_overlap = __DBL_MAX__;
  double c2_overlap = __DBL_MAX__;

  collision_info_t collision1 = compare_collision(shape1, shape2, &c1_overlap);
  collision_info_t collision2 = compare_collision(shape2, shape1, &c2_overlap);

  list_free(shape1);
  list_free(shape2);

  if (!collision1.collided) {
    return collision1;
  }

  if (!collision2.collided) {
    return collision2;
  }

  if (c1_overlap < c2_overlap) {
    return collision1;
  }
  return collision2;
}
