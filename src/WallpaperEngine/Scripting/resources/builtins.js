globalThis.__intervals = Object.create(null);
globalThis.localStorage = globalThis.localStorage || {
  __data: Object.create(null),
  get(key) {
    key = String(key);
    return Object.prototype.hasOwnProperty.call(this.__data, key) ? this.__data[key] : null;
  },
  set(key, value) { this.__data[String(key)] = String(value); },
  remove(key) { delete this.__data[String(key)]; },
  clear() { this.__data = Object.create(null); }
};
globalThis.MediaPlaybackEvent = globalThis.MediaPlaybackEvent || {
  PLAYBACK_STOPPED: 0,
  PLAYBACK_PLAYING: 1,
  PLAYBACK_PAUSED: 2
};

// Vec2, Vec3 and Vec4 as SceneScript documents them: every method returns a new vector, and where Wallpaper Engine
// takes "Number or vector" a number applies to every component. A vector argument without a component (a Vec2
// given to a Vec3) leaves that component as it is.
(() => {
  const define = (name, keys) => {
    const V = class {
      constructor(...args) {
        const [a] = args;
        let values;
        if (typeof a === 'string') {
          values = a.trim().split(/[\s,]+/).map(Number);
        } else if (a !== null && typeof a === 'object') {
          values = keys.map((k) => a[k]);
        } else if (args.length === 1) {
          values = keys.map(() => a);
        } else {
          values = args;
        }
        keys.forEach((k, i) => { this[k] = Number(values[i]) || 0; });
      }
    };
    const map = (v, f) => new V(...keys.map((k) => f(v[k])));
    const zip = (v, o, f) => new V(...keys.map((k) => {
      if (typeof o === 'number') return f(v[k], o);
      return o !== null && typeof o === 'object' && k in o ? f(v[k], o[k]) : v[k];
    }));
    const smooth = (x, lo, hi) => { const t = Math.min(Math.max((x - lo) / (hi - lo), 0), 1); return t * t * (3 - 2 * t); };
    const p = V.prototype;
    p.copy = function () { return new V(this); };
    p.toString = function () { return keys.map((k) => this[k]).join(' '); };
    p.dot = function (o) { return keys.reduce((s, k) => s + this[k] * (o[k] || 0), 0); };
    p.lengthSqr = function () { return this.dot(this); };
    p.length = function () { return Math.sqrt(this.lengthSqr()); };
    p.distanceSqr = function (o) { return this.subtract(o).lengthSqr(); };
    p.distance = function (o) { return Math.sqrt(this.distanceSqr(o)); };
    p.normalize = function () { const l = this.length(); return l > 0 ? this.divide(l) : this.copy(); };
    p.equals = function (o) { return keys.every((k) => Math.abs(this[k] - o[k]) <= 1e-6); };
    p.isFinite = function () { return keys.every((k) => Number.isFinite(this[k])); };
    p.negate = function () { return map(this, (x) => -x); };
    p.add = function (o) { return zip(this, o, (x, y) => x + y); };
    p.subtract = function (o) { return zip(this, o, (x, y) => x - y); };
    p.multiply = function (o) { return zip(this, o, (x, y) => x * y); };
    p.divide = function (o) { return zip(this, o, (x, y) => x / y); };
    p.min = function (o) { return zip(this, o, Math.min); };
    p.max = function (o) { return zip(this, o, Math.max); };
    p.mod = function (o) { return zip(this, o, (x, y) => x - y * Math.floor(x / y)); };
    p.step = function (edge) { return zip(this, edge, (x, e) => (x < e ? 0 : 1)); };
    p.clamp = function (lo, hi) { return this.max(lo).min(hi); };
    p.smoothStep = function (lo, hi) {
      return new V(...keys.map((k) => smooth(this[k], typeof lo === 'number' ? lo : lo[k], typeof hi === 'number' ? hi : hi[k])));
    };
    p.mix = function (o, amount) { return zip(this, o, (x, y) => x + (y - x) * amount); };
    p.reflect = function (n) { return this.subtract(new V(n).multiply(2 * this.dot(n))); };
    p.project = function (o) { const l = new V(o).lengthSqr(); return l > 0 ? new V(o).multiply(this.dot(o) / l) : new V(); };
    p.abs = function () { return map(this, Math.abs); };
    p.sign = function () { return map(this, Math.sign); };
    p.round = function () { return map(this, Math.round); };
    p.floor = function () { return map(this, Math.floor); };
    p.ceil = function () { return map(this, Math.ceil); };
    p.fract = function () { return map(this, (x) => x - Math.floor(x)); };
    Object.defineProperty(V, 'name', { value: name });
    globalThis[name] = V;
    return V;
  };
  const V2 = define('Vec2', ['x', 'y']);
  const V3 = define('Vec3', ['x', 'y', 'z']);
  define('Vec4', ['x', 'y', 'z', 'w']);
  V2.prototype.perpendicular = function () { return new V2(-this.y, this.x); };
  V3.prototype.cross = function (o) {
    return new V3(this.y * o.z - this.z * o.y, this.z * o.x - this.x * o.z, this.x * o.y - this.y * o.x);
  };
  V3.prototype.angleBetween = function (o) {
    const l = this.length() * new V3(o).length();
    return l > 0 ? Math.acos(Math.min(Math.max(this.dot(o) / l, -1), 1)) * 180 / Math.PI : 0;
  };
  V3.prototype.refract = function (n, eta) {
    const d = this.dot(n);
    const k = 1 - eta * eta * (1 - d * d);
    return k < 0 ? new V3() : this.multiply(eta).subtract(new V3(n).multiply(eta * d + Math.sqrt(k)));
  };
})();

// Mat4 as SceneScript documents it: the matrix column by column in m, as thisLayer.getTransformMatrix () fills it
// shortcut: only m, translation, copy and toString; add the rest of Mat4 when a wallpaper needs it
globalThis.Mat4 = class Mat4 {
  constructor() { this.m = [1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1]; }
  translation(position) {
    if (position == null) return new Vec3(this.m[12], this.m[13], this.m[14]);
    const t = new Vec3(position);
    this.m[12] = t.x;
    this.m[13] = t.y;
    // a Vec2 leaves the depth as it is
    if (typeof position !== 'object' || 'z' in position) this.m[14] = t.z;
  }
  copy() { const c = new Mat4(); c.m = this.m.slice(); return c; }
  toString() { return this.m.join(' '); }
};
