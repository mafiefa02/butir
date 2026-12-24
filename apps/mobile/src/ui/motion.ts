import { type CSSTransitionProperties, cubicBezier, Easing } from "react-native-reanimated";

export const EASE_OUT = Easing.bezier(0.23, 1, 0.32, 1);
export const EASE_IN_OUT = Easing.bezier(0.77, 0, 0.175, 1);

/** For a control that shrinks a little under the finger. */
export const PRESS_TRANSITION: CSSTransitionProperties = {
  transitionProperty: ["transform", "opacity"],
  transitionDuration: 120,
  transitionTimingFunction: cubicBezier(0.23, 1, 0.32, 1),
};
