// The WEColor module scripts import. Colors are anything with x, y and z; every component, hue included, is 0..1
export function rgb2hsv(rgb) {
  const max = Math.max(rgb.x, rgb.y, rgb.z);
  const range = max - Math.min(rgb.x, rgb.y, rgb.z);
  let hue = 0;
  if (range > 0) {
    if (max === rgb.x) hue = (rgb.y - rgb.z) / range;
    else if (max === rgb.y) hue = (rgb.z - rgb.x) / range + 2;
    else hue = (rgb.x - rgb.y) / range + 4;
    hue = (hue / 6 + 1) % 1;
  }
  return new Vec3(hue, max > 0 ? range / max : 0, max);
}

export function hsv2rgb(hsv) {
  // the hue wraps around, so a script can feed it a running time
  const hue = (((hsv.x % 1) + 1) % 1) * 6;
  const sector = Math.floor(hue);
  const v = hsv.z;
  const p = v * (1 - hsv.y);
  const q = v * (1 - hsv.y * (hue - sector));
  const t = v * (1 - hsv.y * (1 - hue + sector));
  return new Vec3(...[[v, t, p], [q, v, p], [p, v, t], [p, q, v], [t, p, v], [v, p, q]][sector % 6]);
}

export function normalizeColor(color) {
  return new Vec3(color).divide(255);
}

export function expandColor(color) {
  return new Vec3(color).multiply(255);
}
