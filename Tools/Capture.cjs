const fs = require("fs");
function motion(file) {
  const [hier, anim] = fs
    .readFileSync(
      require("path").join(process.argv[2] || "MotionSource", file + ".bvh"),
      "utf8",
    )
    .split("MOTION");
  let bones = [],
    stack = [],
    count = 0;
  for (let row of hier.split(/\r?\n/)) {
    let [a, ...b] = row.trim().split(/\s+/);
    if (["ROOT", "JOINT", "End"].includes(a)) {
      let bone = { name: b[0], parent: stack.at(-1), channel: 0 };
      bones.push(bone);
      stack.push(bone);
    } else if (a == "OFFSET") stack.at(-1).v = b.map(Number);
    else if (a == "CHANNELS") {
      stack.at(-1).channel = count;
      count += +b[0];
    } else if (a == "}") stack.pop();
  }
  const transform = (m, v) =>
    [0, 3, 6].map((i) => m[i] * v[0] + m[i + 1] * v[1] + m[i + 2] * v[2]);
  const times = (m, n) =>
    m.map((_, i) =>
      [0, 1, 2].reduce(
        (a, k) => a + m[Math.floor(i / 3) * 3 + k] * n[3 * k + (i % 3)],
        0,
      ),
    );
  let data = [];
  for (let row of anim.trim().split(/\r?\n/).slice(3)) {
    let d = row.trim().split(/\s+/).map(Number),
      nodes = {};
    for (let bone of bones) {
      let i = bone.channel || 3,
        [z, y, x] = d.slice(i, i + 3).map((v) => (v * Math.PI) / 180),
        c = Math.cos,
        s = Math.sin;
      let rot = times(
        times(
          [c(z), -s(z), 0, s(z), c(z), 0, 0, 0, 1],
          [c(y), 0, s(y), 0, 1, 0, -s(y), 0, c(y)],
        ),
        [1, 0, 0, 0, c(x), -s(x), 0, s(x), c(x)],
      );
      bone.world = bone.parent ? times(bone.parent.world, rot) : rot;
      nodes[bone.name] = bone.parent
        ? transform(bone.parent.world, bone.v)
        : d.slice(0, 3);
    }
    let pitch = (v) => (Math.atan2(v[2], -v[1]) * 180) / Math.PI;
    let result = [];
    for (let side of ["Left", "Right"]) {
      let [thigh, shin, upper, lower] = ["Leg", "Foot", "ForeArm", "Hand"].map(
        (k) => pitch(nodes[side + k]),
      );
      result.push(thigh, shin - thigh, upper, lower - upper);
    }
    result.push(d[1] * 6, d[3], d[4], d[5]);
    for (let k of ["RightForeArm", "RightHand"]) {
      let v = nodes[k],
        m = Math.hypot(...v);
      result.push(v[2] / m, -v[0] / m, v[1] / m);
    }
    data.push(result);
  }
  return data;
}
let code = "// CMU Graphics Lab, takes 07_01 and 09_01, 60 Hz, degrees.\n";
for (let [id, name, a, b] of [
  ["07_01", "Walk", 78, 210],
  ["09_01", "Run", 6, 94],
]) {
  let rows = motion(id)
    .slice(a, b)
    .filter((v, i) => i % 2 === 0);
  let mean = rows.reduce((a, r) => a + r[8], 0) / rows.length;
  code += "static constexpr float " + name + "Cycle[][12]={\n";
  for (let row of rows) {
    row[8] -= mean;
    code +=
      "{" +
      row
        .slice(0, 12)
        .map((v) => v.toFixed(3) + "f")
        .join(",") +
      "},\n";
  }
  code += "};\n";
}
code +=
  "// CMU 113_24, normalized upper arm and forearm directions in UE axes.\nstatic constexpr float ThrowPose[][7]={\n";
let take = motion("113_24");
for (let index = 312; index <= 414; index += 3) {
  let row = take[index];
  code +=
    "{" +
    [...row.slice(12), row[10]].map((v) => v.toFixed(5) + "f").join(",") +
    "},\n";
}
code += "};\n";
fs.writeFileSync(
  require("path").join(__dirname, "../Source/Ward/Locomotion.inl"),
  code,
);
