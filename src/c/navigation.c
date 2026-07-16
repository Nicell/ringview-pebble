#include "navigation.h"

#include <stdlib.h>

NavigationAction navigation_action_for_swipe(int delta_x, int delta_y,
                                             int minimum_distance) {
  int horizontal = abs(delta_x);
  int vertical = abs(delta_y);
  if (horizontal < minimum_distance && vertical < minimum_distance)
    return NAV_ACTION_NONE;

  if (horizontal > vertical)
    return delta_x > 0 ? NAV_ACTION_BACK : NAV_ACTION_SELECT;

  return delta_y > 0 ? NAV_ACTION_UP : NAV_ACTION_DOWN;
}
