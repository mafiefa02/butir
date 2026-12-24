/** A for the first option. After Z it goes on with AA, AB. */
export const optionLetter = (option: number): string => {
  const letter = String.fromCodePoint(65 + (option % 26));
  return option < 26 ? letter : `${optionLetter(Math.floor(option / 26) - 1)}${letter}`;
};
