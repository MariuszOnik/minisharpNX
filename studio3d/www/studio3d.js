// MiniSharpNX Studio 3D (PLAN-3D.md, punkt 2): model .glb/.gltf -> N kierunkow kamera swiata iso -> format neutralny.
// Kamera, skala i swiatlo tylko z profilu stylu (studio3d/style/<nazwa>.json); ustawienia modelu w <nazwa>.3d.json obok zasobu.
import * as THREE from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { swiatIso, komorkiNaEkran, kamera, katKierunku, NAZWY8 } from './iso.js';

THREE.ColorManagement.enabled = false;      // swiatlo liczone na wartosciach sRGB, jak w M3D (kolory Kenney to sRGB)
const $ = id => document.getElementById(id);

// ---------- serwer ----------
const enc = p => p.split('/').map(encodeURIComponent).join('/');
async function lista(d) { const r = await fetch('/api/lista?d=' + encodeURIComponent(d)); return r.ok ? r.json() : null; }
async function czytajJson(rel) { const r = await fetch('/pliki/' + enc(rel)); if (!r.ok) return null; try { return await r.json(); } catch { return null; } }
async function czytajTekst(rel) { const r = await fetch('/pliki/' + enc(rel)); return r.ok ? r.text() : null; }
async function zapisz(rel, dane) {
    const r = await fetch('/api/zapisz?p=' + encodeURIComponent(rel), { method: 'POST', body: dane });
    if (!r.ok) throw new Error('zapis ' + rel + ': ' + await r.text());
}
function log(t) { console.log(t); fetch('/api/log', { method: 'POST', body: t }).catch(() => {}); }
function status(t, rodzaj = '') { $('status').textContent = t; $('status').className = rodzaj; }
window.addEventListener('error', e => { log('BLAD: ' + e.message); status('Błąd: ' + e.message, 'blad'); });
window.addEventListener('unhandledrejection', e => { log('BLAD: ' + (e.reason && e.reason.message || e.reason)); status('Błąd: ' + (e.reason && e.reason.message || e.reason), 'blad'); });

// ---------- stan ----------
let styl = null, stylNazwa = 'ft', w = null;
const ust = { Skala: 1, Przod: 0, Poprawka: { X: 0, Y: 0, Z: 0 } };   // ustawienia biezacego modelu
let modelSciezka = null;                     // wzgledna w studio_home
let wysokoscM = 0;                           // wysokosc modelu po skali (m)
let pudlo = { X: 1, Y: 1, Z: 1 }, pudloAuto = { X: 1, Y: 1, Z: 1 };
let theta = 0, zoom = 3, kZoom = 3;
let wypalone = null;                         // ostatnie klatki: [{canvas, px, py}]

// scena (mapa: X, Y, Z w gore; metry)
const scena = new THREE.Scene();
const swAmb = new THREE.AmbientLight(0xffffff, 1), swSlonce = new THREE.DirectionalLight(0xffffff, 1);
scena.add(swAmb, swSlonce, swSlonce.target);
const gKier = new THREE.Group(), gCentrum = new THREE.Group(), gPrzod = new THREE.Group(), gOs = new THREE.Group();
gOs.rotation.x = Math.PI / 2;                 // glTF: Y w gore -> Z w gore
gKier.add(gCentrum); gCentrum.add(gPrzod); gPrzod.add(gOs); scena.add(gKier);
let siatka = null, drut = null;

const podRen = new THREE.WebGLRenderer({ antialias: false, alpha: true, preserveDrawingBuffer: true });
podRen.outputColorSpace = THREE.LinearSRGBColorSpace;
podRen.setPixelRatio(1);
podRen.setClearColor(0x000000, 0);
$('podglad').appendChild(podRen.domElement);

// ---------- profil stylu ----------
const POLA = [['sKafel', s => s.Iso, 'Kafel'], ['sProporcja', s => s.Iso, 'Proporcja'], ['sKat', s => s.Iso, 'Kat'],
              ['sJednostkaZ', s => s.Iso, 'JednostkaZ'], ['sPx', s => s, 'PikseliNaMetr'],
              ['sOtoczenie', s => s.Swiatlo, 'Otoczenie'], ['sSila', s => s.Swiatlo, 'Sila'],
              ['sNasycenie', s => s.Kolor, 'Nasycenie'], ['sJasnosc', s => s.Kolor, 'Jasnosc'], ['sKontrast', s => s.Kolor, 'Kontrast']];
// ustawienia fabryczne profilu (jak studio3d/style/ft.json z 2026-12-14); przycisk "Domyslne" - zapis dopiero "Zapisz profil"
const STYL_DOMYSLNY = {
    Iso: { Kafel: 6, Proporcja: 0.5, Kat: 45, JednostkaZ: 7 }, PikseliNaMetr: 40, Kierunki: 8,
    Swiatlo: { Kierunek: [-0.55, 0.25, 0.8], Sila: 0.75, Otoczenie: 0.55 },
    Kolor: { Nasycenie: 1, Jasnosc: 1, Kontrast: 1 }, Material: 'lambert',
    Rodzaje: { matowy: {}, metal: { Jasnosc: 1.0, Blysk: 0.8, Twardosc: 30, Odbicie: 0.35, Niebo: 1.0, Horyzont: 0.45, Ziemia: 0.15, Slonce: 3 } },
};
async function odswiezMetal() {               // otoczenie metalu zalezy od profilu: zbuduj od nowa
    otoczenie = null;
    if (Object.values(ust.Materialy).some(z => z.Rodzaj === 'metal')) await mapaOtoczenia();
}
async function wczytajStyl(n) {
    const s = await (await fetch('/style/' + n + '.json', { cache: 'no-store' })).json();
    s.Iso = s.Iso || { Kafel: 6, Proporcja: 0.5, Kat: 45, JednostkaZ: 7 };
    s.Swiatlo = s.Swiatlo || { Kierunek: [-0.55, 0.25, 0.8], Sila: 0.75, Otoczenie: 0.55 };
    s.Kolor = Object.assign({ Nasycenie: 1, Jasnosc: 1, Kontrast: 1 }, s.Kolor);
    s.Kierunki = s.Kierunki || 8; s.PikseliNaMetr = s.PikseliNaMetr || 40; s.Material = s.Material || 'lambert';
    styl = s; stylNazwa = n;
    for (const [id, o, k] of POLA) $(id).value = o(s)[k];
    log('profil stylu ' + n + ': ' + JSON.stringify(s.Iso) + ' ' + s.PikseliNaMetr + ' px/m');
    przelicz();
}
for (const [id, o, k] of POLA) $(id).addEventListener('input', () => {
    const v = parseFloat($(id).value);
    if (!isFinite(v) || v <= 0 && k !== 'Kat') return;
    o(styl)[k] = v; przelicz();
});
$('styl').addEventListener('change', () => wczytajStyl($('styl').value));
$('stylDomyslny').addEventListener('click', async () => {
    Object.assign(styl, JSON.parse(JSON.stringify(STYL_DOMYSLNY)));
    for (const [id, o, k] of POLA) $(id).value = o(styl)[k];
    await odswiezMetal();
    przelicz();
    status('Profil ' + stylNazwa + ': ustawienia domyślne (zapisz przyciskiem „Zapisz profil”).', 'ok');
});
$('modelDomyslny').addEventListener('click', async () => {
    Object.assign(ust, { Skala: 1, Przod: 0, Poprawka: { X: 0, Y: 0, Z: 0 }, Materialy: {} });
    $('mSkala').value = 1; $('mPrzod').value = '0';
    await pokazMaterialy();
    przelicz(); dopasuj();
    status('Model: ustawienia domyślne (zapiszą się przy wypaleniu).', 'ok');
});
$('zapiszStyl').addEventListener('click', async () => {
    const r = await fetch('/api/styl?n=' + encodeURIComponent(stylNazwa), { method: 'POST', body: JSON.stringify(styl, null, 2) + '\n' });
    status(r.ok ? 'Zapisano profil studio3d/style/' + stylNazwa + '.json' : 'Nie zapisano profilu: ' + await r.text(), r.ok ? 'ok' : 'blad');
});

// ---------- przegladarka plikow ----------
let folder = localStorage.getItem('s3d.folder') || 'Kenney/kenney_space-kit/Models/GLTF format';
async function pokazFolder(d) {
    let l = await lista(d);
    if (!l) { d = ''; l = await lista(''); }
    folder = d; localStorage.setItem('s3d.folder', d);
    $('sciezka').textContent = 'studio_home/' + d;
    const p = $('pliki'); p.innerHTML = '';
    const dodaj = (tekst, kl, fn) => { const e = document.createElement('div'); e.textContent = tekst; e.className = kl; e.onclick = fn; p.appendChild(e); return e; };
    if (d) dodaj('..', 'folder', () => pokazFolder(d.split('/').slice(0, -1).join('/')));
    for (const f of l.foldery) dodaj(f, 'folder', () => pokazFolder(d ? d + '/' + f : f));
    for (const f of l.pliki) if (/\.(glb|gltf)$/i.test(f)) {
        const rel = d ? d + '/' + f : f;
        const e = dodaj(f, 'model' + (rel === modelSciezka ? ' wybrany' : ''), () => {
            for (const x of p.querySelectorAll('.wybrany')) x.classList.remove('wybrany');
            e.classList.add('wybrany'); wczytajModel(rel);
        });
    }
}

// ---------- model ----------
const loader = new GLTFLoader();
function naLambert(m) {
    const t = m.map; if (t) t.colorSpace = THREE.NoColorSpace;
    return new THREE.MeshLambertMaterial({ name: m.name, color: m.color ? m.color.clone() : 0xffffff, map: t || null, vertexColors: !!m.vertexColors,
        transparent: !!m.transparent, opacity: m.opacity ?? 1, alphaTest: m.alphaTest || 0, side: m.side });
}
async function wczytajModel(rel) {
    status('Wczytuję ' + rel + '…');
    const g = await loader.loadAsync('/pliki/' + enc(rel));
    gOs.clear();
    const sc = g.scene;
    let siatek = 0, troj = 0;
    sc.updateMatrixWorld(true);
    sc.traverse(o => {
        if (!o.isMesh) return;
        siatek++; troj += (o.geometry.index ? o.geometry.index.count : o.geometry.attributes.position.count) / 3;
        if (styl.Material === 'lambert') o.material = Array.isArray(o.material) ? o.material.map(naLambert) : naLambert(o.material);
        else for (const m of [].concat(o.material)) if (m.map) m.map.colorSpace = THREE.NoColorSpace;
        o.userData.geo0 = o.geometry; o.userData.mat0 = o.material; o.userData.M = o.matrixWorld.clone();  // do podmiany tekstur
    });
    gOs.add(sc);
    modelSciezka = rel;
    const nazwa = rel.split('/').pop().replace(/\.(glb|gltf)$/i, '');
    $('nazwa').value = nazwa;
    $('folder').value = folderWBibliotece(rel);
    // ustawienia modelu: z Assets/<folder>/<nazwa>.3d.json, jesli juz wypalany
    Object.assign(ust, { Skala: 1, Przod: 0, Poprawka: { X: 0, Y: 0, Z: 0 }, Materialy: {} });
    const zap = await czytajJson(sciezkaWyniku() + '.3d.json');
    if (zap && zap.Model === rel) { ust.Skala = zap.Skala ?? 1; ust.Przod = zap.Przod ?? 0; ust.Poprawka = Object.assign({ X: 0, Y: 0, Z: 0 }, zap.Poprawka); ust.Materialy = zap.Materialy || {}; }
    if (Object.values(ust.Materialy).some(z => z.Rodzaj === 'metal')) await mapaOtoczenia();
    await pokazMaterialy();
    $('mSkala').value = ust.Skala; $('mPrzod').value = String(ust.Przod);
    $('modelInfo').textContent = nazwa + ': siatek ' + siatek + ', trójkątów ' + troj + ', klipów ' + g.animations.length + (zap && zap.Model === rel ? ' (ustawienia z ' + nazwa + '.3d.json)' : '');
    log('model ' + rel + ': siatek ' + siatek + ', trojkatow ' + troj + ', klipow ' + g.animations.length);
    wypalone = null; $('klatki').innerHTML = '';
    status('');
    przelicz();
    dopasuj();
}
// ---------- tekstury materialow (opcja A): plik powtarzalny + rzut z trzech stron ----------
const tekstury = new Map();                  // sciezka -> THREE.Texture
function tekstura(rel) {
    if (!tekstury.has(rel)) {
        let gotowa; const p = new Promise(ok => gotowa = ok);
        const t = new THREE.TextureLoader().load('/pliki/' + enc(rel), () => { gotowa(); rysujPodglad(); }, undefined, () => { gotowa(); status('Nie ma tekstury ' + rel, 'blad'); });
        t.userData.gotowa = p;
        t.wrapS = t.wrapT = THREE.RepeatWrapping; t.colorSpace = THREE.NoColorSpace;
        t.minFilter = THREE.LinearMipmapLinearFilter; t.anisotropy = 4;
        tekstury.set(rel, t);
    }
    return tekstury.get(rel);
}
// UV z rzutu: kazdy trojkat na plaszczyzne, do ktorej jest najbardziej zwrocony; jednostki = metry / m na powtorzenie
function uvZRzutu(geo0, M, mnoz) {
    const g = (geo0.index ? geo0.toNonIndexed() : geo0.clone());
    const p = g.attributes.position, uv = new Float32Array(p.count * 2);
    const a = new THREE.Vector3(), b = new THREE.Vector3(), c = new THREE.Vector3(), n = new THREE.Vector3(), e = new THREE.Vector3();
    for (let i = 0; i < p.count; i += 3) {
        a.fromBufferAttribute(p, i).applyMatrix4(M); b.fromBufferAttribute(p, i + 1).applyMatrix4(M); c.fromBufferAttribute(p, i + 2).applyMatrix4(M);
        n.subVectors(b, a).cross(e.subVectors(c, a));
        const ax = Math.abs(n.x), ay = Math.abs(n.y), az = Math.abs(n.z);
        [a, b, c].forEach((v, k) => {
            const [u, w] = ax >= ay && ax >= az ? [v.z, v.y] : ay >= az ? [v.x, v.z] : [v.x, v.y];
            uv[(i + k) * 2] = u * mnoz; uv[(i + k) * 2 + 1] = w * mnoz;
        });
    }
    g.setAttribute('uv', new THREE.BufferAttribute(uv, 2));
    return g;
}
function nazwyMaterialow() {
    const s = new Set();
    gOs.traverse(o => { if (o.isMesh && o.userData.mat0) for (const m of [].concat(o.userData.mat0)) s.add(m.name || '(bez nazwy)'); });
    return [...s];
}
// rodzaje materialow (PLAN-3D 3b): ustawienia w profilu stylu "Rodzaje", w modelu tylko przypisanie materialu
const RODZAJE_DOMYSLNE = { matowy: {}, metal: { Jasnosc: 1.0, Blysk: 0.8, Twardosc: 30, Odbicie: 0.35, Niebo: 1.0, Horyzont: 0.45, Ziemia: 0.15, Slonce: 3 } };
let otoczenie = null;                        // mapa otoczenia (odbicia metalu), z rendererem podgladu
// Metal stylizowany (nie PBR: fizyczny metal bez odbic wychodzi czarny): kolor modelu oswietlony jak matowy
// + blysk slonca (Phong) + domieszka odbicia otoczenia (kostka: niebo / horyzont / ziemia + slonce), w ukladzie Z w gore.
async function mapaOtoczenia() {
    if (otoczenie) return otoczenie;
    const r = rodzaj('metal'), niebo = r.Niebo ?? 1.0, horyzont = r.Horyzont ?? 0.45, ziemia = r.Ziemia ?? 0.15, slonce = r.Slonce ?? 3;
    const sc = new THREE.Scene();
    const g = new THREE.SphereGeometry(10, 64, 32), p = g.attributes.position, kol = new Float32Array(p.count * 3);
    for (let i = 0; i < p.count; i++) {
        const z = p.getZ(i) / 10;               // -1 dol .. 1 gora (kula obrocona tak, ze biegun = Z)
        const v = z > 0 ? horyzont + (niebo - horyzont) * Math.min(1, z * 2.5) : horyzont + (ziemia - horyzont) * Math.min(1, -z * 4);
        kol[i * 3] = kol[i * 3 + 1] = kol[i * 3 + 2] = v;
    }
    g.setAttribute('color', new THREE.BufferAttribute(kol, 3));
    sc.add(new THREE.Mesh(g, new THREE.MeshBasicMaterial({ vertexColors: true, side: THREE.BackSide })));
    const L = new THREE.Vector3(...styl.Swiatlo.Kierunek).normalize();
    const kula = new THREE.Mesh(new THREE.SphereGeometry(1.5, 16, 8), new THREE.MeshBasicMaterial({ color: new THREE.Color(slonce, slonce, slonce) }));
    kula.position.copy(L).multiplyScalar(8);
    sc.add(kula);
    const rt = new THREE.WebGLCubeRenderTarget(128);
    const cc = new THREE.CubeCamera(0.1, 100, rt);
    cc.up.set(0, 0, 1);
    cc.update(podRen, sc);
    otoczenie = rt.texture;
    return otoczenie;
}
function rodzaj(n) { return Object.assign({}, RODZAJE_DOMYSLNE[n] || {}, (styl.Rodzaje || {})[n] || {}); }
function zastosujTekstury() {
    gOs.traverse(o => {
        if (!o.isMesh || !o.userData.mat0 || Array.isArray(o.userData.mat0)) return;
        const m0 = o.userData.mat0, z = ust.Materialy[m0.name || '(bez nazwy)'] || {};
        let mapa = null;
        if (z.Tekstura) {
            const metry = z.Metry > 0 ? z.Metry : 1;
            o.geometry = uvZRzutu(o.userData.geo0, o.userData.M, ust.Skala / metry);
            mapa = tekstura(z.Tekstura);
        } else o.geometry = o.userData.geo0;
        if (z.Rodzaj === 'metal' && otoczenie) {
            const r = rodzaj('metal');
            o.material = new THREE.MeshPhongMaterial({ name: m0.name, color: m0.color.clone().multiplyScalar(r.Jasnosc ?? 1), map: mapa || m0.map,
                specular: new THREE.Color().setScalar(r.Blysk ?? 0.8), shininess: r.Twardosc ?? 30,
                envMap: otoczenie, combine: THREE.MixOperation, reflectivity: r.Odbicie ?? 0.35, side: m0.side });
        } else if (mapa) {
            const m = m0.clone(); m.map = mapa; m.needsUpdate = true; o.material = m;
        } else o.material = m0;
    });
}
async function pokazMaterialy() {
    const d = $('materialy'); d.innerHTML = '';
    const l = await lista('Tekstury'), dl = $('listaTekstur'); dl.innerHTML = '';
    for (const f of (l ? l.pliki : [])) if (/\.(png|jpe?g)$/i.test(f) && !/_(surowa|2x2)\./.test(f)) { const o = document.createElement('option'); o.value = 'Tekstury/' + f; dl.appendChild(o); }
    const rodzaje = Object.keys(Object.assign({}, RODZAJE_DOMYSLNE, styl.Rodzaje || {}));
    for (const n of nazwyMaterialow()) {
        const z = ust.Materialy[n] || {};
        const r1 = document.createElement('div'); r1.className = 'pole';
        const lab = document.createElement('label'); lab.textContent = n; lab.style.color = 'var(--tekst)';
        const rs = document.createElement('select');
        for (const k of rodzaje) { const o = document.createElement('option'); o.textContent = k; rs.appendChild(o); }
        rs.value = z.Rodzaj || 'matowy';
        r1.append(lab, rs);
        const r2 = document.createElement('div'); r2.className = 'pole'; r2.style.paddingLeft = '14px';
        const t = document.createElement('input'); t.setAttribute('list', 'listaTekstur'); t.placeholder = 'tekstura (brak = kolor)'; t.value = z.Tekstura || ''; t.style.width = '170px';
        const mt = document.createElement('input'); mt.type = 'number'; mt.step = '0.1'; mt.min = '0.05'; mt.value = z.Metry || 1; mt.title = 'metry na powtórzenie';
        r2.append(t, mt, document.createTextNode('m'));
        const zmien = async () => {
            const w = {};
            if (rs.value !== 'matowy') w.Rodzaj = rs.value;
            if (t.value.trim()) { w.Tekstura = t.value.trim(); w.Metry = parseFloat(mt.value) || 1; }
            if (Object.keys(w).length) ust.Materialy[n] = w; else delete ust.Materialy[n];
            if (w.Rodzaj === 'metal') await mapaOtoczenia();
            przelicz();
        };
        rs.onchange = t.onchange = mt.onchange = zmien;
        d.append(r1, r2);
    }
}

$('mSkala').addEventListener('input', () => { const v = parseFloat($('mSkala').value); if (v > 0) { ust.Skala = v; przelicz(); } });
$('mWys').addEventListener('change', () => {
    const v = parseFloat($('mWys').value);
    if (v > 0 && wysokoscM > 0) { ust.Skala = +(ust.Skala * v / wysokoscM).toFixed(4); $('mSkala').value = ust.Skala; przelicz(); }
});
$('mPrzod').addEventListener('change', () => { ust.Przod = parseInt($('mPrzod').value); przelicz(); });

// polozenie modelu: srodek podstawy w (0, 0, 0); pudelko z prostopadloscianu modelu (w kierunku 0, bez obrotu)
function ustawModel() {
    gOs.scale.setScalar(ust.Skala);
    gPrzod.rotation.z = ust.Przod * Math.PI / 180;
    gKier.rotation.z = 0; gCentrum.position.set(0, 0, 0);
    scena.updateMatrixWorld(true);
    const b = new THREE.Box3().setFromObject(gCentrum, true);
    if (b.isEmpty()) { wysokoscM = 0; return new THREE.Vector3(); }
    const c = b.getCenter(new THREE.Vector3()), r = b.getSize(new THREE.Vector3());
    gCentrum.position.set(-c.x, -c.y, -b.min.z);
    wysokoscM = r.z;
    return r;
}

function przelicz() {
    if (!styl) return;
    w = swiatIso(styl);
    const L = new THREE.Vector3(...styl.Swiatlo.Kierunek).normalize();
    swSlonce.position.copy(L); swSlonce.target.position.set(0, 0, 0);
    swAmb.intensity = styl.Swiatlo.Otoczenie * Math.PI;         // three dzieli przez pi (BRDF Lamberta)
    swSlonce.intensity = styl.Swiatlo.Sila * Math.PI;
    $('stylInfo').textContent = 'komórka mapy: ' + w.komXY.toFixed(3) + ' m, jednostka Z: ' + w.komZ.toFixed(3) +
        ' m, kamera ' + (w.e * 180 / Math.PI).toFixed(1) + '° w dół, osie pod ' + styl.Iso.Kat + '°, kierunków: ' + styl.Kierunki;
    zastosujTekstury();
    const r = ustawModel();
    pudloAuto = { X: Math.max(1, Math.ceil(Math.max(r.x, r.y) / w.komXY - 1e-6)), Y: Math.max(1, Math.ceil(r.z / w.komZ - 1e-6)) };
    pudloAuto.Z = pudloAuto.X;
    for (const k of ['X', 'Y', 'Z']) pudlo[k] = Math.max(1, pudloAuto[k] + (ust.Poprawka[k] || 0));
    if (document.activeElement !== $('mWys')) $('mWys').value = wysokoscM ? wysokoscM.toFixed(2) : '';
    pokazPudlo();
    budujPomoce();
    rysujPodglad();
}

function pokazPudlo() {
    const p = $('pudlo'); p.innerHTML = '';
    const opis = { X: 'X (szerokość)', Y: 'Y (wysokość)', Z: 'Z (głębokość)' };
    for (const k of ['X', 'Y', 'Z']) {
        const l = document.createElement('span'); l.textContent = opis[k]; l.className = 'info';
        const v = document.createElement('b'); v.textContent = pudlo[k];
        const a = document.createElement('span'); a.className = 'info';
        const po = ust.Poprawka[k] || 0; a.textContent = 'auto ' + pudloAuto[k] + (po ? (po > 0 ? ' +' : ' ') + po : '');
        const m = document.createElement('button'); m.textContent = '−'; m.onclick = () => { ust.Poprawka[k] = (ust.Poprawka[k] || 0) - 1; przelicz(); };
        const pl = document.createElement('button'); pl.textContent = '+'; pl.onclick = () => { ust.Poprawka[k] = (ust.Poprawka[k] || 0) + 1; przelicz(); };
        p.append(l, a, m, v, pl);
    }
}

// rog pudelka na ziemi (min X, min Y) = punkt rysowania w grze (Stwor/OdtwarzaczAnim: ToScreen(X, Y, Z) -> PX, PY)
function rogPudla() { return new THREE.Vector3(-pudlo.X * w.komXY / 2, -pudlo.Z * w.komXY / 2, 0); }

function budujPomoce() {
    for (const o of [siatka, drut]) if (o) { scena.remove(o); o.geometry.dispose(); }
    const A = rogPudla(), n = 4, pts = [];
    for (let i = -n; i <= n + pudlo.X; i++) pts.push(A.x + i * w.komXY, A.y - n * w.komXY, 0, A.x + i * w.komXY, A.y + (n + pudlo.Z) * w.komXY, 0);
    for (let j = -n; j <= n + pudlo.Z; j++) pts.push(A.x - n * w.komXY, A.y + j * w.komXY, 0, A.x + (n + pudlo.X) * w.komXY, A.y + j * w.komXY, 0);
    const gs = new THREE.BufferGeometry(); gs.setAttribute('position', new THREE.Float32BufferAttribute(pts, 3));
    siatka = new THREE.LineSegments(gs, new THREE.LineBasicMaterial({ color: 0x55606e }));
    const sx = pudlo.X * w.komXY, sy = pudlo.Z * w.komXY, sz = pudlo.Y * w.komZ;
    drut = new THREE.LineSegments(new THREE.EdgesGeometry(new THREE.BoxGeometry(sx, sy, sz)), new THREE.LineBasicMaterial({ color: 0xffd54a }));
    drut.position.set(A.x + sx / 2, A.y + sy / 2, sz / 2);
    scena.add(siatka, drut);
}

// promien (px) wokol rogu pudla, w ktorym miesci sie model w kazdym kierunku
function promienPx() {
    const b = new THREE.Box3().setFromObject(gCentrum, true);
    if (b.isEmpty()) return 32;
    const rxy = Math.max(Math.hypot(b.min.x, b.min.y), Math.hypot(b.max.x, b.min.y), Math.hypot(b.min.x, b.max.y), Math.hypot(b.max.x, b.max.y));
    const A = rogPudla();
    return Math.ceil(w.k * (Math.hypot(A.x, A.y) + rxy + Math.max(b.max.z, pudlo.Y * w.komZ))) + 2;
}

// ---------- podglad ----------
// Wypelnia okno; srodek modelu w srodku okna (+ przesuniecie myszka). Obraz liczony w pikselach gry i powiekszany
// (zoom >= 1: pikselowo, jak w grze; < 1: pomniejszony, zeby zobaczyc duzy model). Punkt gry (rog pudla) na pelnym pikselu.
const ZOOMY = [0.25, 0.5, 1, 2, 3, 4, 5, 6, 8, 10];
let panX = 0, panY = 0;                       // przesuniecie widoku (piksele ekranu)
function srodekModelu() {
    const b = new THREE.Box3().setFromObject(gCentrum, true);
    return b.isEmpty() ? new THREE.Vector3() : b.getCenter(new THREE.Vector3());
}
function rysujPodglad() {
    if (!w) return;
    gKier.rotation.z = Math.PI - theta;
    siatka.visible = $('pokSiatka').checked; drut.visible = $('pokPudlo').checked;
    const okno = $('podglad'), OW = Math.max(100, okno.clientWidth), OH = Math.max(100, okno.clientHeight);
    const W = Math.max(16, Math.floor(OW / zoom)), H = Math.max(16, Math.floor(OH / zoom));
    const A = rogPudla(), C = srodekModelu();
    const d = naEkranM(C.x - A.x, C.y - A.y, C.z - A.z);            // srodek modelu wzgledem rogu pudla (px gry)
    const px = Math.round(W / 2 + panX / zoom - d[0]), py = Math.round(H / 2 + panY / zoom - d[1]);
    const cam = kamera(w, A, W, H, px, py, 1000);
    podRen.setSize(W, H, false);
    podRen.domElement.style.width = W * zoom + 'px'; podRen.domElement.style.height = H * zoom + 'px';
    podRen.domElement.style.imageRendering = zoom >= 1 ? 'pixelated' : 'auto';
    podRen.domElement.style.filter = filtrCss();
    podRen.render(scena, cam);
    $('zoomTxt').textContent = zoom + '×';
    let st = ((theta * 180 / Math.PI) % 360 + 360) % 360;
    $('katTxt').textContent = 'obrót ' + st.toFixed(0) + '° (0° = przód na +Y mapy)' + (wysokoscM ? ', wysokość ' + wysokoscM.toFixed(2) + ' m = ' + Math.round(wysokoscM * w.k * Math.cos(w.e)) + ' px' : '') + '  |  lewy: obrót, prawy / Shift: przesuń, kółko: powiększ';
}
function naEkranM(x, y, z) { const c = komorkiNaEkran(w, x / w.komXY, y / w.komXY, z / w.komZ); return c; }
// najwieksze powiekszenie, przy ktorym caly model (w kazdym kierunku) miesci sie w oknie
function dopasuj() {
    if (!w) return;
    const okno = $('podglad'), R = promienPx() - 2;
    const b = new THREE.Box3().setFromObject(gCentrum, true);
    const hz = b.isEmpty() ? 0 : b.max.z * w.k * Math.cos(w.e);
    const sz = 2 * Math.max(8, R - Math.hypot(rogPudla().x, rogPudla().y) * w.k), wys = sz * w.prop + hz + 8;
    let z = ZOOMY[0];
    for (const k of ZOOMY) if (sz * k <= okno.clientWidth * 0.9 && wys * k <= okno.clientHeight * 0.9) z = k;
    zoom = z; panX = panY = 0; rysujPodglad();
}
function zmienZoom(o) { const i = ZOOMY.indexOf(zoom); zoom = ZOOMY[Math.max(0, Math.min(ZOOMY.length - 1, (i < 0 ? 2 : i) + o))]; rysujPodglad(); }
function przyciskiKierunkow() {
    const p = $('kierunki'); p.innerHTML = '';
    const n = styl ? styl.Kierunki : 8;
    for (let d = 0; d < n; d++) {
        const b = document.createElement('button'); b.textContent = d + (n === 8 ? ' ' + NAZWY8[d] : '');
        b.onclick = () => { theta = d * 2 * Math.PI / n; rysujPodglad(); };
        p.appendChild(b);
    }
}
{
    let tryb = null, ox = 0, oy = 0;
    const el = $('podglad');
    el.addEventListener('contextmenu', e => e.preventDefault());
    el.addEventListener('pointerdown', e => {
        tryb = (e.button === 2 || e.button === 1 || e.shiftKey) ? 'przesun' : 'obroc';
        ox = e.clientX; oy = e.clientY; el.setPointerCapture(e.pointerId); el.style.cursor = tryb === 'przesun' ? 'move' : 'grabbing';
    });
    el.addEventListener('pointermove', e => {
        if (!tryb) return;
        if (tryb === 'obroc') theta += (e.clientX - ox) * 0.01; else { panX += e.clientX - ox; panY += e.clientY - oy; }
        ox = e.clientX; oy = e.clientY; rysujPodglad();
    });
    el.addEventListener('pointerup', () => { tryb = null; el.style.cursor = ''; });
    el.addEventListener('wheel', e => { e.preventDefault(); zmienZoom(e.deltaY < 0 ? 1 : -1); }, { passive: false });
    window.addEventListener('resize', () => rysujPodglad());
}
$('zMinus').onclick = () => zmienZoom(-1);
$('zPlus').onclick = () => zmienZoom(1);
$('dopasuj').onclick = dopasuj;
$('pokPudlo').onchange = $('pokSiatka').onchange = rysujPodglad;

// ---------- wypalanie ----------
// wynik wypalania idzie do Biblioteki (PLAN-STUDIO, decyzja 8): Assets/<folder>/<nazwa>; do gry przez Studio PC „Dodaj do projektu”
function sciezkaWyniku() { return 'Assets/' + $('folder').value.replace(/\\/g, '/').replace(/^\/+|\/+$/g, '') + '/' + $('nazwa').value.trim(); }
// Kenney/kenney_space-kit/Models/... -> Animacje/Kenney/space-kit; inne zrodla -> Animacje/<pierwszy folder>
function folderWBibliotece(rel) {
    const cz = rel.split('/');
    if (cz[0] === 'Kenney' && cz.length > 2) return 'Animacje/Kenney/' + cz[1].replace(/^kenney_/, '').replace(/_[0-9.]+$/, '');
    return 'Animacje/' + (cz.length > 1 ? cz[0] : 'Modele');
}

async function licencja(rel) {
    const cz = rel.split('/');
    for (let i = cz.length - 1; i > 0; i--) {
        const d = cz.slice(0, i).join('/'), l = await lista(d);
        const f = l && l.pliki.find(n => /^licen[cs]e/i.test(n));
        if (f) {
            const t = (await czytajTekst(d + '/' + f)) || '';
            const cc0 = /CC0|Creative Commons Zero/i.test(t), kenney = /kenney/i.test(t);
            return (cc0 ? 'CC0' : 'zobacz ' + f) + (kenney ? ' (Kenney, www.kenney.nl)' : '') + ' – ' + d + '/' + f;
        }
    }
    return 'nieznana';
}

function filtrCss() { const k = styl.Kolor; return 'saturate(' + k.Nasycenie + ') brightness(' + k.Jasnosc + ') contrast(' + k.Kontrast + ')'; }
function korektaKoloru(ctx, W, H) {
    const k = styl.Kolor;
    if (k.Nasycenie === 1 && k.Jasnosc === 1 && k.Kontrast === 1) return;
    const im = ctx.getImageData(0, 0, W, H), d = im.data, s = k.Nasycenie;
    const M = [0.213 + 0.787 * s, 0.715 - 0.715 * s, 0.072 - 0.072 * s,
               0.213 - 0.213 * s, 0.715 + 0.285 * s, 0.072 - 0.072 * s,
               0.213 - 0.213 * s, 0.715 - 0.715 * s, 0.072 + 0.928 * s];
    const f = v => Math.max(0, Math.min(255, Math.round(((Math.max(0, Math.min(1, v)) * k.Jasnosc) - 0.5) * k.Kontrast * 255 + 127.5)));
    for (let i = 0; i < d.length; i += 4) {
        if (!d[i + 3]) continue;
        const r = d[i] / 255, g = d[i + 1] / 255, b = d[i + 2] / 255;
        const r2 = M[0] * r + M[1] * g + M[2] * b, g2 = M[3] * r + M[4] * g + M[5] * b, b2 = M[6] * r + M[7] * g + M[8] * b;
        d[i] = f(r2); d[i + 1] = f(g2); d[i + 2] = f(b2);
    }
    ctx.putImageData(im, 0, 0);
}
function wycinek(ctx, W, H) {
    const d = ctx.getImageData(0, 0, W, H).data;
    let x0 = W, y0 = H, x1 = -1, y1 = -1;
    for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) if (d[(y * W + x) * 4 + 3]) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    if (x1 < 0) return { x: 0, y: 0, w: 1, h: 1, pusta: true };
    return { x: x0, y: y0, w: x1 - x0 + 1, h: y1 - y0 + 1 };
}

$('wypal').addEventListener('click', async () => {
    if (!modelSciezka) return status('Najpierw wybierz model.', 'blad');
    const nazwa = $('nazwa').value.trim();
    if (!/^[\w\- ]+$/.test(nazwa)) return status('Nazwa: tylko litery, cyfry, - i _.', 'blad');
    await Promise.all([...tekstury.values()].map(t => t.userData.gotowa));     // tekstury wczytane, zanim wypalimy
    const N = styl.Kierunki, R = promienPx(), W = 2 * R, H = 2 * R;
    const wypRen = podRen;                    // ten sam renderer co podglad (mapa otoczenia jest jego)
    wypRen.setSize(W, H, false);
    const cam = kamera(w, rogPudla(), W, H, R, R, 1000);
    siatka.visible = drut.visible = false;
    const tmp = document.createElement('canvas'); tmp.width = W; tmp.height = H;
    const tctx = tmp.getContext('2d', { willReadFrequently: true });
    const klatki = [];
    for (let d = 0; d < N; d++) {
        gKier.rotation.z = katKierunku(d, N);
        wypRen.render(scena, cam);
        tctx.clearRect(0, 0, W, H); tctx.drawImage(wypRen.domElement, 0, 0);
        korektaKoloru(tctx, W, H);
        const r = wycinek(tctx, W, H);
        const c = document.createElement('canvas'); c.width = r.w; c.height = r.h;
        if (!r.pusta) c.getContext('2d').drawImage(tmp, r.x, r.y, r.w, r.h, 0, 0, r.w, r.h);
        klatki.push({ canvas: c, px: R - r.x, py: R - r.y });
    }
    // arkusze: klatki w rzedach, najwyzej 2048 x 2048
    const MAX = 2048, ramki = [], arkusze = [];
    let ark = null, x = 0, y = 0, rzad = 0;
    const nowy = () => { ark = { w: 0, h: 0, el: [] }; arkusze.push(ark); x = 0; y = 0; rzad = 0; };
    nowy();
    for (const k of klatki) {
        const kw = k.canvas.width, kh = k.canvas.height;
        if (x + kw > MAX) { x = 0; y += rzad; rzad = 0; }
        if (y + kh > MAX) nowy();
        ark.el.push([k, x, y]);
        ramki.push({ A: arkusze.length - 1, X: x, Y: y, W: kw, H: kh, PX: k.px, PY: k.py });
        x += kw; rzad = Math.max(rzad, kh); ark.w = Math.max(ark.w, x); ark.h = Math.max(ark.h, y + rzad);
    }
    const wynik = sciezkaWyniku(), folderWyn = wynik.slice(0, wynik.lastIndexOf('/') + 1);
    const plikiArk = [];
    for (let i = 0; i < arkusze.length; i++) {
        const a = arkusze[i], c = document.createElement('canvas'); c.width = a.w; c.height = a.h;
        const ctx = c.getContext('2d');
        for (const [k, ax, ay] of a.el) ctx.drawImage(k.canvas, ax, ay);
        const plik = nazwa + '/Obiekt' + (i ? '_' + i : '') + '.png';
        await zapisz(folderWyn + plik, await new Promise(ok => c.toBlob(ok, 'image/png')));
        plikiArk.push(plik);
    }
    const lic = await licencja(modelSciezka);
    const j = '{"Wersja":1,"Zrodlo":' + JSON.stringify(modelSciezka) + ',"Licencja":' + JSON.stringify(lic) +
        ',"Styl":{"Nazwa":' + JSON.stringify(stylNazwa) + ',"Wersja":' + (styl.Wersja || 1) + '},\n"Arkusze":' + JSON.stringify(plikiArk) +
        ',\n"Ramki":[' + ramki.map(r => JSON.stringify(r)).join(',') + '],\n"Pudlo":' + JSON.stringify({ X: pudlo.X, Y: pudlo.Y, Z: pudlo.Z }) +
        ',\n"Animacje":[\n' + JSON.stringify({ Nazwa: 'Obiekt', Kierunki: N, Ramek: 1, Pierwsza: 0, Petla: true, Skok: 0, Kroki: [{ Klatka: 0, Czas: 100 }] }) + ']}\n';
    await zapisz(wynik + '.json', j);
    await zapisz(wynik + '.3d.json', JSON.stringify({ Model: modelSciezka, Skala: ust.Skala, Przod: ust.Przod, Poprawka: ust.Poprawka, Materialy: ust.Materialy, Styl: stylNazwa }, null, 2) + '\n');
    log('wypalono ' + wynik + '.json: ' + N + ' kierunkow, pudlo ' + JSON.stringify(pudlo) + ', ramki ' + JSON.stringify(ramki));
    wypalone = klatki;
    pokazKlatki();
    status('Zapisano ' + wynik + '.json (+ ' + plikiArk.join(', ') + ', ' + nazwa + '.3d.json)\nPudło ' + pudlo.X + '×' + pudlo.Y + '×' + pudlo.Z + ', licencja: ' + lic, 'ok');
    rysujPodglad();
});

// klatki z nakladka: pudelko i punkt liczone wzorem gry (iso_to_screen), nie kamera three - widac, czy sie zgadzaja
function pokazKlatki() {
    const p = $('klatki'); p.innerHTML = '';
    $('kZoomTxt').textContent = kZoom + '×';
    if (!wypalone) return;
    const N = wypalone.length, nak = $('nakladka').checked;
    const rog = [];
    for (let i = 0; i < 8; i++) rog.push(komorkiNaEkran(w, (i & 1) ? pudlo.X : 0, (i & 2) ? pudlo.Z : 0, (i & 4) ? pudlo.Y : 0));
    wypalone.forEach((k, d) => {
        const kw = k.canvas.width, kh = k.canvas.height;
        let x0 = 0, y0 = 0, x1 = kw, y1 = kh;
        if (nak) for (const [sx, sy] of rog) { x0 = Math.min(x0, k.px + sx - 1); y0 = Math.min(y0, k.py + sy - 1); x1 = Math.max(x1, k.px + sx + 1); y1 = Math.max(y1, k.py + sy + 1); }
        x0 = Math.floor(x0); y0 = Math.floor(y0); x1 = Math.ceil(x1); y1 = Math.ceil(y1);
        const c = document.createElement('canvas'), s = kZoom;
        c.width = (x1 - x0) * s; c.height = (y1 - y0) * s;
        const ctx = c.getContext('2d'); ctx.imageSmoothingEnabled = false;
        ctx.drawImage(k.canvas, -x0 * s, -y0 * s, kw * s, kh * s);
        if (nak) {
            ctx.strokeStyle = 'rgba(255,213,74,.9)'; ctx.lineWidth = 1;
            ctx.beginPath();
            for (let a = 0; a < 8; a++) for (const b of [1, 2, 4]) if (!(a & b)) {
                const P = rog[a], Q = rog[a | b];
                ctx.moveTo((k.px + P[0] - x0) * s, (k.py + P[1] - y0) * s); ctx.lineTo((k.px + Q[0] - x0) * s, (k.py + Q[1] - y0) * s);
            }
            ctx.stroke();
            ctx.fillStyle = '#ff3b3b'; ctx.fillRect((k.px - x0) * s - 2, (k.py - y0) * s - 2, 4, 4);
        }
        const box = document.createElement('div'); box.className = 'klatka';
        const pod = document.createElement('div'); pod.textContent = d + (N === 8 ? ' ' + NAZWY8[d] : '') + '  ' + kw + '×' + kh + ' p(' + k.px + ',' + k.py + ')';
        const rzad = document.createElement('div'); rzad.style.display = 'flex'; rzad.style.gap = '4px'; rzad.style.alignItems = 'flex-end';
        rzad.appendChild(c);
        if ($('porownaj').checked && N === 8 && /\/Models\/[^/]+\/[^/]+$/.test(modelSciezka)) {
            // gotowy render Kenney przyciety do sylwetki, w tej samej wysokosci co nasza klatka
            const kc = document.createElement('canvas'); kc.title = 'gotowy render Kenney (Isometric/…_' + NAZWY8[d] + '.png)';
            const im = new Image();
            im.onload = () => {
                const t = document.createElement('canvas'); t.width = im.width; t.height = im.height;
                const tc = t.getContext('2d', { willReadFrequently: true }); tc.drawImage(im, 0, 0);
                const r = wycinek(tc, im.width, im.height);
                const h = kh * s; kc.height = h; kc.width = Math.max(1, Math.round(r.w * h / r.h));
                const kx = kc.getContext('2d'); kx.imageSmoothingEnabled = true; kx.drawImage(t, r.x, r.y, r.w, r.h, 0, 0, kc.width, kc.height);
                rzad.appendChild(kc);
            };
            im.src = '/pliki/' + enc(modelSciezka.replace(/\/Models\/[^/]+\/([^/]+)\.(glb|gltf)$/i, '/Isometric/$1_' + NAZWY8[d] + '.png'));
        }
        box.append(rzad, pod); p.appendChild(box);
    });
}
$('nakladka').onchange = $('porownaj').onchange = pokazKlatki;
$('kMinus').onclick = () => { kZoom = Math.max(1, kZoom - 1); pokazKlatki(); };
$('kPlus').onclick = () => { kZoom = Math.min(8, kZoom + 1); pokazKlatki(); };

// ---------- projekty i mapy ----------
async function projekty() {
    const l = await lista(''), wyn = [];
    for (const f of l.foldery) {
        if (['Kenney', 'FT', 'build', 'lib', 'mapy'].includes(f)) continue;
        const z = await lista(f);
        if (z && (z.pliki.includes('start.json') || z.foldery.includes('zasoby') || z.foldery.includes('mapy'))) wyn.push(f);
    }
    return wyn;
}
async function wypelnijMapy() {
    const pr = $('mapaProjekt').value, l = await lista(pr + '/mapy'), s = $('mapaNazwa');
    s.innerHTML = '';
    for (const m of (l ? l.foldery : [])) { const o = document.createElement('option'); o.textContent = m; s.appendChild(o); }
    pokazIso();
}
async function pokazIso() {
    const j = await czytajJson($('mapaProjekt').value + '/mapy/' + $('mapaNazwa').value + '/iso.json');
    $('mapaInfo').textContent = j ? 'Kafel ' + j.Kafel + ', Proporcja ' + j.Proporcja + ', Kąt ' + j.Kat + ', JednostkaZ ' + j.JednostkaZ : 'brak iso.json';
    return j;
}
$('zMapy').onclick = async () => {
    const s = $('mapaProjekt'); s.innerHTML = '';
    for (const p of await projekty()) { const o = document.createElement('option'); o.textContent = p; s.appendChild(o); }
    s.value = localStorage.getItem('s3d.mapaProjekt') || 'TestSkryptow'; await wypelnijMapy(); $('dlgMapa').showModal();
};
$('mapaProjekt').onchange = () => { localStorage.setItem('s3d.mapaProjekt', $('mapaProjekt').value); wypelnijMapy(); };
$('mapaNazwa').onchange = pokazIso;
$('mapaAnuluj').onclick = () => $('dlgMapa').close();
$('mapaOk').onclick = async () => {
    const j = await pokazIso();
    if (j) {
        for (const k of ['Kafel', 'Proporcja', 'Kat', 'JednostkaZ']) if (typeof j[k] === 'number') styl.Iso[k] = j[k];
        for (const [id, o, k] of POLA) $(id).value = o(styl)[k];
        log('swiat z mapy ' + $('mapaProjekt').value + '/' + $('mapaNazwa').value + ': ' + JSON.stringify(styl.Iso));
        przelicz();
        status('Wzięto świat z mapy ' + $('mapaNazwa').value + ' (Zapisz profil, żeby zapamiętać).', 'ok');
    }
    $('dlgMapa').close();
};

// ---------- start ----------
(async () => {
    const st = await (await fetch('/api/style')).json();
    for (const n of st) { const o = document.createElement('option'); o.textContent = n; $('styl').appendChild(o); }
    $('styl').value = st.includes('ft') ? 'ft' : st[0];
    await wczytajStyl($('styl').value);
    przyciskiKierunkow();
    await pokazFolder(folder);
    const q = new URLSearchParams(location.search).get('model');
    if (q) await wczytajModel(q);
    log('Studio 3D gotowe');
    if (q && new URLSearchParams(location.search).get('wypal')) { $('wypal').click(); }   // test bez klikania (tools/studio3d.ps1 -Test)
})();
