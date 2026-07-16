#pragma once

typedef enum {
  NAV_ACTION_NONE = 0,
  NAV_ACTION_UP,
  NAV_ACTION_DOWN,
  NAV_ACTION_SELECT,
  NAV_ACTION_BACK
} NavigationAction;

NavigationAction navigation_action_for_swipe(int delta_x, int delta_y,
                                             int minimum_distance);
