/** One name for each line. Empty lines and the spaces around a name do not count. */
export const studentNames = (text: string) =>
  text
    .split(/\r?\n/)
    .map((line) => line.trim().replaceAll(/\s+/g, " "))
    .filter((line) => line !== "");
