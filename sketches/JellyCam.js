// p5.js reference with independent tentacle sway and lengths; firmware centers this 160x120 scene in 176x144.
let particles = [];
function setup() {
  createCanvas(160, 120);
  pixelDensity(1);
  for (let i = 0; i < 12; i++) {
    particles.push({x: random(width), y: random(height), speed: random(0.01, 0.04)});
  }
}
function draw() {
  background(0);
  let t = millis() / 1000;
  stroke(85);
  strokeWeight(1);
  for (let p of particles) {
    point(p.x, p.y);
    p.y = (p.y + p.speed) % height;
  }
  translate(80 + 9 * sin(t * 0.32), 36 + 5 * sin(t * 0.85));
  rotate(0.06 * sin(t * 0.4));
  let r = 19 + 2 * sin(t * 1.7);
  let b = 14 - 1.5 * sin(t * 1.7);
  noFill();
  stroke(255, 165);
  strokeWeight(0.65);
  const swayRate = [1.31, 1.47, 1.36, 1.53, 1.25, 1.43, 1.33, 1.50, 1.39];
  const lengthScale = [0.96, 1.25, 1.03, 0.98, 1.30, 1.05, 0.94, 1.22, 1.01];
  for (let i = 0; i < 9; i++) {
    let u = i / 4 - 1;
    beginShape();
    for (let j = 0; j <= 60; j++) {
      let s = j / 60;
      let x = u * r * 0.9 + 7 * s * sin(7 * s - t * swayRate[i] + i * 0.45);
      let y = 3 * sqrt(1 - u * u) + s * (48 - 9 * u * u) * lengthScale[i];
      vertex(x, y);
    }
    endShape();
  }
  fill(255, 14);
  stroke(220);
  strokeWeight(0.8);
  beginShape();
  for (let a = PI; a <= TWO_PI; a += 0.05) vertex(r * cos(a), b * sin(a));
  vertex(r, 0);
  for (let a = 0; a <= PI; a += 0.05) vertex(r * cos(a), 3 * sin(a));
  endShape(CLOSE);
}
