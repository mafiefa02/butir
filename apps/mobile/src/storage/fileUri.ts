/** Turns a file path into an address. A name can hold characters that mean something in one. */
export const fileUri = (path: string) =>
  `file://${path.split("/").map(encodeURIComponent).join("/")}`;
