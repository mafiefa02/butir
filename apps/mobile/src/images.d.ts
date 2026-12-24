// Metro turns an imported image into a number that identifies the asset.
declare module "*.jpg" {
  const image: number;
  export default image;
}
