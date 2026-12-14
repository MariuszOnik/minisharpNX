// Studio 3D: rzut swiata iso z parametrow jak IsoWorld (modules/iso/iso_sort.c: iso_set) i kamera three.js,
// ktora daje dokladnie ten sam obraz. Nic na sztywno: wszystko z profilu stylu ("Iso", "PikseliNaMetr").
//
// Gra (iso_to_screen):  sx = m11*x + m12*y,  sy = -(m21*x + m22*y + z*JednostkaZ)   (x, y, z w komorkach mapy)
//   kat = 90 - Kat,  S = Kafel*sqrt(2),  m11 = cos(kat)*S, m12 = -sin(kat)*S, m21 = sin(kat)*S*Proporcja, m22 = cos(kat)*S*Proporcja
// Kamera rownolegla, ktora to daje (k = piksele na metr):
//   nachylenie e = asin(Proporcja),  obrot osi: na ekranie w prawo = (cos kat, -sin kat, 0), w glab = (sin kat, cos kat, 0)
//   komorka XY = S / k metrow,  komorka Z = JednostkaZ / (k * cos e) metrow
import * as THREE from 'three';

export function swiatIso(styl) {
    const iso = styl.Iso, k = styl.PikseliNaMetr;
    const prop = Math.min(0.999, Math.max(0.05, iso.Proporcja));
    const kat = (90 - iso.Kat) * Math.PI / 180, c = Math.cos(kat), s = Math.sin(kat);
    const S = iso.Kafel * Math.SQRT2;
    const e = Math.asin(prop);
    const w = {
        k, kat, e, prop,
        m11: c * S, m12: -s * S, m21: s * S * prop, m22: c * S * prop, tileH: iso.JednostkaZ,
        komXY: S / k,                                   // metry na komorke mapy (X i Y)
        komZ: iso.JednostkaZ / (k * Math.cos(e)),       // metry na jednostke wysokosci
        prawo: new THREE.Vector3(c, -s, 0),             // kierunek "w prawo na ekranie" na ziemi (mapa: X, Y, Z w gore)
        wglab: new THREE.Vector3(s, c, 0),              // kierunek "w gore ekranu / w glab" na ziemi
    };
    // kamera patrzy w glab i w dol pod katem e
    w.przod = w.wglab.clone().multiplyScalar(Math.cos(e)).add(new THREE.Vector3(0, 0, -Math.sin(e)));
    return w;
}

// punkt w metrach (mapa: X, Y, Z w gore) -> przesuniecie na ekranie w pikselach, wzorem gry
export function naEkran(w, x, y, z) {
    const cx = x / w.komXY, cy = y / w.komXY, cz = z / w.komZ;
    return [w.m11 * cx + w.m12 * cy, -(w.m21 * cx + w.m22 * cy + cz * w.tileH)];
}
// to samo w komorkach mapy
export function komorkiNaEkran(w, cx, cy, cz) {
    return [w.m11 * cx + w.m12 * cy, -(w.m21 * cx + w.m22 * cy + cz * w.tileH)];
}

// Kamera rownolegla: punkt "cel" (metry) trafia w naroznik piksela (polW, polH) obrazka szer x wys.
export function kamera(w, cel, szer, wys, polW, polH, zasieg) {
    const k = w.k;
    const cam = new THREE.OrthographicCamera(-polW / k, (szer - polW) / k, polH / k, -(wys - polH) / k, 0.01, zasieg * 2);
    cam.up.set(0, 0, 1);
    cam.position.copy(cel).addScaledVector(w.przod, -zasieg);
    cam.lookAt(cel);
    cam.updateMatrixWorld(true);
    cam.updateProjectionMatrix();
    return cam;
}

// kierunek d z n: 0 = przod modelu na +Y mapy (na ekranie lewo-gora przy Kat 45), dalej zgodnie z zegarem co 360/n.
// Model z glTF (Y w gore, przod +Z) po obrocie o +90 st. wokol X patrzy na -Y; obrot wokol Z o (pi - theta) -> theta.
export function katKierunku(d, n) { return Math.PI - d * 2 * Math.PI / n; }
export const NAZWY8 = ['NW', 'N', 'NE', 'E', 'SE', 'S', 'SW', 'W'];
