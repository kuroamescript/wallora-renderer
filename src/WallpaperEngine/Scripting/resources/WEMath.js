// The WEMath module scripts import: angle units and interpolation
export const deg2rad = Math.PI / 180;
export const rad2deg = 180 / Math.PI;

export function mix(a, b, amount) {
  return typeof a === 'number' ? a + (b - a) * amount : a.mix(b, amount);
}

export function smoothStep(min, max, value) {
  const t = Math.min(Math.max((value - min) / (max - min), 0), 1);
  return t * t * (3 - 2 * t);
}
