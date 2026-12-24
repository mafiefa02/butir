import * as Option from "effect/Option";

/** Reads what a teacher typed. Anything else than digits, or a number below `min`, is nothing. */
export const wholeNumber = (text: string, { min }: { readonly min: number }) => {
  const trimmed = text.trim();
  if (!/^\d{1,9}$/.test(trimmed)) return Option.none<number>();
  return Option.filter(Option.some(Number(trimmed)), (value) => value >= min);
};
