// MiniSharpNX Studio 3D - maly serwer (PLAN-3D.md, punkt 2). Bez zaleznosci poza Node.
//   node studio3d/serwer.mjs [folder studio_home] [port]
// Tylko 127.0.0.1. Czyta pliki z studio_home (projekty gier, paczki Kenney przez dowiazanie). Pisze tylko:
//   - w Bibliotece studio_home/Assets (PLAN-STUDIO, decyzja 8), poza dowiazaniami do zrodel - wypalone zasoby i profile modeli,
//   - w studio3d/style/*.json - profile stylu.
import http from 'node:http';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const TU = path.dirname(fileURLToPath(import.meta.url));
const HOME = path.resolve(process.argv[2] || path.join(TU, '..', 'build', 'studio_home'));
const PORT = Number(process.argv[3] || 8642);

const TYPY = {
    '.html': 'text/html; charset=utf-8', '.js': 'text/javascript; charset=utf-8', '.mjs': 'text/javascript; charset=utf-8',
    '.json': 'application/json; charset=utf-8', '.css': 'text/css; charset=utf-8', '.png': 'image/png',
    '.glb': 'model/gltf-binary', '.gltf': 'model/gltf+json', '.bin': 'application/octet-stream', '.txt': 'text/plain; charset=utf-8',
    '.jpg': 'image/jpeg', '.jpeg': 'image/jpeg',
};

// zapis tylko do Biblioteki: <home>/Assets, i to naprawde w niej - nie przez dowiazanie do zrodel (Assets/Grafika/Kenney,
// Assets/Kafle/FT...): najblizszy istniejacy folder po rozwinieciu dowiazan musi lezec w prawdziwym Assets
function wBibliotece(p) {
    let assets;
    try { assets = fs.realpathSync(path.join(HOME, 'Assets')); } catch { return false; }
    let d = p;
    while (!fs.existsSync(d)) { const up = path.dirname(d); if (up === d) return false; d = up; }
    let real;
    try { real = fs.realpathSync(d); } catch { return false; }
    return (real === assets || real.startsWith(assets + path.sep)) && p.startsWith(path.join(HOME, 'Assets') + path.sep);
}

// sciezka wzgledna z URL -> bezwzgledna w korzeniu; null = wychodzi poza korzen
function wKorzeniu(korzen, wzgl) {
    const p = path.resolve(korzen, '.' + path.posix.normalize('/' + (wzgl || '')).replace(/\\/g, '/'));
    return p === korzen || p.startsWith(korzen + path.sep) ? p : null;
}

function wyslij(res, kod, tresc, typ = 'text/plain; charset=utf-8') {
    res.writeHead(kod, { 'Content-Type': typ, 'Cache-Control': 'no-store' });
    res.end(tresc);
}

function plik(res, p) {
    fs.stat(p, (e, st) => {
        if (e || !st.isFile()) return wyslij(res, 404, 'nie ma pliku');
        res.writeHead(200, { 'Content-Type': TYPY[path.extname(p).toLowerCase()] || 'application/octet-stream', 'Cache-Control': 'no-store' });
        fs.createReadStream(p).pipe(res);
    });
}

function cialo(req) {
    return new Promise((ok, zle) => {
        const cz = []; let n = 0;
        req.on('data', c => { n += c.length; if (n > 64 << 20) { zle(new Error('za duzo danych')); req.destroy(); } else cz.push(c); });
        req.on('end', () => ok(Buffer.concat(cz)));
        req.on('error', zle);
    });
}

async function api(req, res, u) {
    const q = u.searchParams;
    if (u.pathname === '/api/lista') {                       // {foldery:[...], pliki:[...]} w folderze studio_home
        const p = wKorzeniu(HOME, q.get('d') || '');
        if (!p) return wyslij(res, 403, 'poza studio_home');
        let wpisy;
        try { wpisy = fs.readdirSync(p, { withFileTypes: true }); } catch { return wyslij(res, 404, 'nie ma folderu'); }
        const foldery = [], pliki = [];
        for (const w of wpisy) {
            let folder = w.isDirectory();
            if (w.isSymbolicLink()) { try { folder = fs.statSync(path.join(p, w.name)).isDirectory(); } catch { continue; } }
            (folder ? foldery : pliki).push(w.name);
        }
        const por = (a, b) => a.localeCompare(b, 'pl', { numeric: true });
        return wyslij(res, 200, JSON.stringify({ foldery: foldery.sort(por), pliki: pliki.sort(por) }), TYPY['.json']);
    }
    if (u.pathname === '/api/zapisz' && req.method === 'POST') {   // ?p=<sciezka w studio_home>, cialo = bajty pliku
        const wzgl = (q.get('p') || '').replace(/\\/g, '/').replace(/^\/+/, '');
        const p = wKorzeniu(HOME, wzgl);
        if (!p || !wzgl || !wBibliotece(p)) return wyslij(res, 403, 'tu nie wolno zapisywac (tylko Assets/, bez dowiazan do zrodel): ' + wzgl);
        const dane = await cialo(req);
        fs.mkdirSync(path.dirname(p), { recursive: true });
        fs.writeFileSync(p, dane);
        console.log('zapisano', wzgl, dane.length, 'B');
        return wyslij(res, 200, 'ok');
    }
    if (u.pathname === '/api/style') {                       // nazwy profili stylu
        const l = fs.readdirSync(path.join(TU, 'style')).filter(n => n.endsWith('.json')).map(n => n.slice(0, -5));
        return wyslij(res, 200, JSON.stringify(l), TYPY['.json']);
    }
    if (u.pathname === '/api/styl' && req.method === 'POST') {   // ?n=<nazwa>, cialo = JSON profilu
        const n = q.get('n') || '';
        if (!/^[A-Za-z0-9_-]+$/.test(n)) return wyslij(res, 400, 'zla nazwa profilu');
        const dane = await cialo(req);
        try { JSON.parse(dane.toString('utf8')); } catch { return wyslij(res, 400, 'to nie JSON'); }
        fs.writeFileSync(path.join(TU, 'style', n + '.json'), dane);
        console.log('zapisano profil stylu', n);
        return wyslij(res, 200, 'ok');
    }
    if (u.pathname === '/api/log' && req.method === 'POST') {    // dziennik strony w konsoli serwera
        console.log('[strona]', (await cialo(req)).toString('utf8'));
        return wyslij(res, 200, 'ok');
    }
    return wyslij(res, 404, 'nie ma takiego API');
}

const serwer = http.createServer(async (req, res) => {
    try {
        const u = new URL(req.url, 'http://localhost');
        const sc = decodeURIComponent(u.pathname);
        if (sc.startsWith('/api/')) return await api(req, res, u);
        if (sc.startsWith('/pliki/')) { const p = wKorzeniu(HOME, sc.slice(7)); return p ? plik(res, p) : wyslij(res, 403, 'poza studio_home'); }
        if (sc.startsWith('/three/')) { const p = wKorzeniu(path.join(TU, 'node_modules', 'three'), sc.slice(7)); return p ? plik(res, p) : wyslij(res, 403, 'nie'); }
        if (sc.startsWith('/style/')) { const p = wKorzeniu(path.join(TU, 'style'), sc.slice(7)); return p ? plik(res, p) : wyslij(res, 403, 'nie'); }
        if (sc === '/' ) return plik(res, path.join(TU, 'index.html'));
        const p = wKorzeniu(path.join(TU, 'www'), sc);
        return p ? plik(res, p) : wyslij(res, 403, 'nie');
    } catch (e) {
        console.error(e);
        wyslij(res, 500, String(e && e.message || e));
    }
});

serwer.listen(PORT, '127.0.0.1', () => {
    console.log('Studio 3D: http://127.0.0.1:' + PORT + '/   (studio_home: ' + HOME + ')');
});
