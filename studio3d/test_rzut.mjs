// Test: kamera three.js z iso.js rzutuje tak samo jak gra (iso_to_screen). node studio3d/test_rzut.mjs
import * as THREE from 'three';
import { swiatIso, naEkran, kamera } from './www/iso.js';
const profile = [
    { Iso: { Kafel: 6, Proporcja: 0.5, Kat: 45, JednostkaZ: 7 }, PikseliNaMetr: 40 },
    { Iso: { Kafel: 32, Proporcja: 0.5, Kat: 45, JednostkaZ: 32 }, PikseliNaMetr: 64 },
    { Iso: { Kafel: 10, Proporcja: 0.6, Kat: 30, JednostkaZ: 12 }, PikseliNaMetr: 25 },
];
let zle = 0;
for (const p of profile) {
    const w = swiatIso(p), cel = new THREE.Vector3(0.3, -0.2, 0.1), W = 200, H = 160, pw = 90, ph = 110;
    const cam = kamera(w, cel, W, H, pw, ph, 50);
    let maks = 0;
    for (let i = 0; i < 200; i++) {
        const v = new THREE.Vector3(Math.random() * 4 - 2, Math.random() * 4 - 2, Math.random() * 3);
        const n = v.clone().project(cam);
        const px = (n.x + 1) / 2 * W, py = (1 - n.y) / 2 * H;
        const g = naEkran(w, v.x - cel.x, v.y - cel.y, v.z - cel.z);
        maks = Math.max(maks, Math.abs(px - (pw + g[0])), Math.abs(py - (ph + g[1])));
    }
    console.log(JSON.stringify(p.Iso), 'px/m', p.PikseliNaMetr, 'komXY', w.komXY.toFixed(4), 'komZ', w.komZ.toFixed(4), 'max blad px', maks.toExponential(2));
    if (maks > 1e-3) zle++;
}
console.log(zle ? 'BLAD' : 'OK'); process.exit(zle ? 1 : 0);
