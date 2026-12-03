/* =====================================================================
   Géométrie de référence, en JavaScript, côté page uniquement.
   Sert d'oracle pour les vérifications et pour le calque « Référence ».
   N'a aucun lien avec le C++ : les algorithmes du projet ne sont pas touchés.
   ===================================================================== */
'use strict';

const Geo = (() => {
  const orient = (a, b, c) => (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);

  function inCircle(a, b, c, d) { // a, b, c en sens trigo : > 0 si d est dans le cercle
    const ax = a.x - d.x, ay = a.y - d.y, bx = b.x - d.x, by = b.y - d.y, cx = c.x - d.x, cy = c.y - d.y;
    return (ax*ax + ay*ay) * (bx*cy - cx*by) - (bx*bx + by*by) * (ax*cy - cx*ay) + (cx*cx + cy*cy) * (ax*by - bx*ay);
  }

  function circumcircle(a, b, c) {
    const d = 2 * (a.x * (b.y - c.y) + b.x * (c.y - a.y) + c.x * (a.y - b.y));
    if (Math.abs(d) < 1e-9) return null;
    const a2 = a.x*a.x + a.y*a.y, b2 = b.x*b.x + b.y*b.y, c2 = c.x*c.x + c.y*c.y;
    const x = (a2 * (b.y - c.y) + b2 * (c.y - a.y) + c2 * (a.y - b.y)) / d;
    const y = (a2 * (c.x - b.x) + b2 * (a.x - c.x) + c2 * (b.x - a.x)) / d;
    return { x, y, r: Math.hypot(a.x - x, a.y - y) };
  }

  // Enveloppe stricte (sans points alignés), sens trigonométrique
  function hull(P) { return monotone(P, true); }
  // Enveloppe qui garde les points alignés sur le bord (pour Euler et la triangulation)
  function hullWithBoundary(P) { return monotone(P, false); }
  function monotone(P, strict) {
    const s = P.slice().sort((a, b) => a.x - b.x || a.y - b.y), lo = [], up = [];
    const bad = (o) => strict ? o <= 0 : o < 0;
    for (const p of s) { while (lo.length >= 2 && bad(orient(lo[lo.length-2], lo[lo.length-1], p))) lo.pop(); lo.push(p); }
    for (let i = s.length - 1; i >= 0; i--) { const p = s[i]; while (up.length >= 2 && bad(orient(up[up.length-2], up[up.length-1], p))) up.pop(); up.push(p); }
    up.pop(); lo.pop(); return lo.concat(up);
  }

  const polyArea = (H) => Math.abs(H.reduce((s, p, i) => s + (p.x * H[(i+1) % H.length].y - H[(i+1) % H.length].x * p.y), 0)) / 2;
  const triArea = (t) => Math.abs(orient(t[0], t[1], t[2])) / 2;
  const allCollinear = (P) => P.length < 3 || P.every(p => Math.abs(orient(P[0], P[1], p)) < 1e-9);

  // Triangulation incrémentale (points triés par x), comme dans le cours
  function triangulate(P) {
    const s = P.slice().sort((a, b) => a.x - b.x || a.y - b.y), tris = [];
    if (s.length < 3) return tris;
    let k = 2;
    while (k < s.length && orient(s[0], s[1], s[k]) === 0) k++;
    if (k === s.length) return tris;
    for (let i = 0; i < k - 1; i++) tris.push(orient(s[i], s[i+1], s[k]) > 0 ? [s[i], s[i+1], s[k]] : [s[i], s[k], s[i+1]]);
    for (let q = k + 1; q < s.length; q++) {
      const H = hullWithBoundary(s.slice(0, q));
      for (let i = 0; i < H.length; i++) { const a = H[i], b = H[(i+1) % H.length]; if (orient(a, b, s[q]) < 0) tris.push([a, s[q], b]); }
    }
    return tris;
  }

  const key = (a, b) => { const ka = a.x + ',' + a.y, kb = b.x + ',' + b.y; return ka < kb ? ka + '|' + kb : kb + '|' + ka; };
  function edgeMap(tris) {
    const map = new Map();
    tris.forEach((t, ti) => { for (let e = 0; e < 3; e++) { const k = key(t[e], t[(e+1) % 3]); (map.get(k) || map.set(k, []).get(k)).push([ti, e]); } });
    return map;
  }

  // Flips de Lawson avec une pile d'arêtes à tester et une adjacence mise à jour à chaque flip
  // (O(flips) au lieu de reconstruire toutes les arêtes à chaque fois)
  function delaunay(P) {
    const ccw = (a, b, c) => (orient(a, b, c) > 0 ? [a, b, c] : [a, c, b]);
    const tris = triangulate(P).map((t) => ccw(t[0], t[1], t[2]));
    const map = new Map();
    const addT = (ti) => { const t = tris[ti]; for (let e = 0; e < 3; e++) { const k = key(t[e], t[(e + 1) % 3]); (map.get(k) || map.set(k, new Set()).get(k)).add(ti); } };
    const remT = (ti) => { const t = tris[ti]; for (let e = 0; e < 3; e++) { const set = map.get(key(t[e], t[(e + 1) % 3])); if (set) set.delete(ti); } };
    tris.forEach((_, i) => addT(i));
    const stack = [...map.keys()], queued = new Set(stack);
    const push = (a, b) => { const k = key(a, b); if (!queued.has(k)) { queued.add(k); stack.push(k); } };
    let flips = 0, guard = 0;
    while (stack.length && guard++ < 500000) {
      const k = stack.pop(); queued.delete(k);
      const set = map.get(k);
      if (!set || set.size !== 2) continue;
      const [t1, t2] = [...set], A = tris[t1], C = tris[t2];
      let e1 = 0; while (e1 < 3 && key(A[e1], A[(e1 + 1) % 3]) !== k) e1++;
      if (e1 === 3) continue;
      const u = A[e1], v = A[(e1 + 1) % 3], w1 = A[(e1 + 2) % 3], w2 = C.find((p) => p !== u && p !== v);
      if (!w2 || inCircle(A[0], A[1], A[2], w2) <= 1e-6 * scaleOf(A)) continue;
      remT(t1); remT(t2);
      tris[t1] = ccw(w1, u, w2); tris[t2] = ccw(w1, w2, v);
      addT(t1); addT(t2);
      flips++;
      push(w1, u); push(u, w2); push(w2, v); push(v, w1);
    }
    return { tris, flips };
  }
  const scaleOf = (t) => { const d = Math.max(1, Math.hypot(t[1].x - t[0].x, t[1].y - t[0].y)); return d * d * d * d * 1e-6; };

  // Arêtes non conformes au critère de Delaunay dans une triangulation donnée
  function nonDelaunayEdges(tris) {
    let bad = 0;
    for (const pair of edgeMap(tris).values()) {
      if (pair.length !== 2) continue;
      const A = tris[pair[0][0]], C = tris[pair[1][0]];
      const d = C.find(p => !A.some(q => q.x === p.x && q.y === p.y));
      if (!d) continue;
      const ccw = orient(A[0], A[1], A[2]) > 0 ? A : [A[0], A[2], A[1]];
      if (inCircle(ccw[0], ccw[1], ccw[2], d) > 1e-6 * scaleOf(A)) bad++;
    }
    return bad;
  }

  // Triangles dont le cercle circonscrit contient strictement un autre point (test complet,
  // contrairement à nonDelaunayEdges qui ne regarde que les arêtes partagées par deux triangles)
  function nonEmptyCircles(tris, points) {
    let bad = 0;
    for (const t of tris) {
      const c = circumcircle(t[0], t[1], t[2]);
      if (!c) continue;
      const r2 = c.r * c.r, tol = 1e-9 * r2 + 1e-6;
      const own = (p) => t.some((q) => q.x === p.x && q.y === p.y);
      if (points.some((p) => !own(p) && (p.x - c.x) ** 2 + (p.y - c.y) ** 2 < r2 - tol)) bad++;
    }
    return bad;
  }

  // Quatre points cocycliques ou plus : la triangulation de Delaunay n'est pas unique
  function hasCocircular(tris) {
    for (const pair of edgeMap(tris).values()) {
      if (pair.length !== 2) continue;
      const A = tris[pair[0][0]], C = tris[pair[1][0]];
      const d = C.find(p => !A.some(q => q.x === p.x && q.y === p.y));
      if (!d) continue;
      const ccw = orient(A[0], A[1], A[2]) > 0 ? A : [A[0], A[2], A[1]];
      if (Math.abs(inCircle(ccw[0], ccw[1], ccw[2], d)) <= 1e-6 * scaleOf(A)) return true;
    }
    return false;
  }

  function voronoiSegments(tris) {
    const segs = [];
    for (const pair of edgeMap(tris).values()) {
      if (pair.length === 2) {
        const c1 = circumcircle(...tris[pair[0][0]]), c2 = circumcircle(...tris[pair[1][0]]);
        if (c1 && c2) segs.push([c1, c2]);
      } else if (pair.length === 1) { // arête du bord : demi-droite vers l'extérieur
        const [ti, e] = pair[0], t = tris[ti], a = t[e], b = t[(e+1) % 3], c = circumcircle(...t);
        if (!c) continue;
        const ccw = orient(t[0], t[1], t[2]) > 0;
        let dx = b.y - a.y, dy = -(b.x - a.x); if (!ccw) { dx = -dx; dy = -dy; }
        const len = Math.hypot(dx, dy) || 1;
        segs.push([c, { x: c.x + dx / len * 8000, y: c.y + dy / len * 8000 }]);
      }
    }
    return segs;
  }

  function circleSegments(tris, n = 28) {
    const segs = [];
    for (const t of tris) {
      const c = circumcircle(...t); if (!c || c.r > 50000) continue;
      for (let i = 0; i < n; i++) {
        const a0 = i / n * Math.PI * 2, a1 = (i + 1) / n * Math.PI * 2;
        segs.push([{ x: c.x + Math.cos(a0) * c.r, y: c.y + Math.sin(a0) * c.r }, { x: c.x + Math.cos(a1) * c.r, y: c.y + Math.sin(a1) * c.r }]);
      }
    }
    return segs;
  }

  /* ---- Voronoï par intersection de demi-plans : même méthode que UVoronoiDiagram (C++),
     écrite à part. P sans doublons. Renvoie [{ site, poly: [{x, y}], nb: [indice du voisin
     de l'arête poly[k] -> poly[k+1], ou -1 pour le cadre] }], chaque poly en sens trigo. ---- */
  function voronoiBounds(P) {
    const xs = P.map((p) => p.x), ys = P.map((p) => p.y);
    const minX = Math.min(...xs), maxX = Math.max(...xs), minY = Math.min(...ys), maxY = Math.max(...ys);
    const m = Math.max(0.5 * Math.max(maxX - minX, maxY - minY), 100);
    return { minX: minX - m, minY: minY - m, maxX: maxX + m, maxY: maxY + m };
  }
  function voronoiCells(P, B) {
    const scale = Math.max(B.maxX - B.minX, B.maxY - B.minY), eps = 1e-9 * scale, merge = 1e-6 * scale;
    return P.map((pi, i) => {
      let poly = [{ x: B.minX, y: B.minY, nb: -1 }, { x: B.maxX, y: B.minY, nb: -1 }, { x: B.maxX, y: B.maxY, nb: -1 }, { x: B.minX, y: B.maxY, nb: -1 }];
      P.forEach((pj, j) => {
        if (j === i) return;
        const dx = pj.x - pi.x, dy = pj.y - pi.y, L = Math.hypot(dx, dy); if (!L) return;
        const nx = dx / L, ny = dy / L, mx = (pi.x + pj.x) / 2, my = (pi.y + pj.y) / 2;
        const f = (v) => nx * (v.x - mx) + ny * (v.y - my), out = [];
        poly.forEach((a, k) => {
          const b = poly[(k + 1) % poly.length], fa = f(a), fb = f(b), ina = fa <= eps, inb = fb <= eps;
          if (ina) out.push(a);
          if (ina !== inb) { const t = Math.min(1, Math.max(0, fa / (fa - fb))); out.push({ x: a.x + (b.x - a.x) * t, y: a.y + (b.y - a.y) * t, nb: ina ? j : a.nb }); }
        });
        poly = out;
        for (let k = 0; poly.length > 3 && k < poly.length;) { const q = poly[(k + 1) % poly.length]; if (Math.hypot(poly[k].x - q.x, poly[k].y - q.y) <= merge) poly.splice(k, 1); else k++; }
      });
      return { site: pi, poly: poly.map((v) => ({ x: v.x, y: v.y })), nb: poly.map((v) => v.nb) };
    });
  }
  // Construction pas à pas d'une région, comme UVoronoiDiagram::ComputeVoronoiCellSteps (C++) :
  // étape 0 = le cadre, puis une étape par médiatrice essayée, du site le plus proche au plus loin,
  // avec le même arrêt anticipé. -> { steps: [{ nb, poly, removed, cut }], skipped }
  function voronoiCellSteps(P, i, B) {
    const scale = Math.max(B.maxX - B.minX, B.maxY - B.minY), eps = 1e-9 * scale, merge = 1e-6 * scale, pi = P[i];
    const clip = (poly, a, b, label) => {
      const dx = b.x - a.x, dy = b.y - a.y, L = Math.hypot(dx, dy); if (!L) return poly;
      const nx = dx / L, ny = dy / L, mx = (a.x + b.x) / 2, my = (a.y + b.y) / 2, f = (v) => nx * (v.x - mx) + ny * (v.y - my), out = [];
      poly.forEach((p, k) => {
        const q = poly[(k + 1) % poly.length], fa = f(p), fb = f(q), ina = fa <= eps, inb = fb <= eps;
        if (ina) out.push(p);
        if (ina !== inb) { const t = Math.min(1, Math.max(0, fa / (fa - fb))); out.push({ x: p.x + (q.x - p.x) * t, y: p.y + (q.y - p.y) * t, nb: ina ? label : p.nb }); }
      });
      return out;
    };
    const area = (poly) => poly.reduce((s, p, k) => { const q = poly[(k + 1) % poly.length]; return s + p.x * q.y - q.x * p.y; }, 0) / 2;
    let poly = [{ x: B.minX, y: B.minY, nb: -1 }, { x: B.maxX, y: B.minY, nb: -1 }, { x: B.maxX, y: B.maxY, nb: -1 }, { x: B.minX, y: B.maxY, nb: -1 }];
    const steps = [{ nb: -1, poly: poly.slice(), removed: [], cut: false }];
    const order = P.map((_, j) => j).filter((j) => j !== i).sort((a, b) => Math.hypot(P[a].x - pi.x, P[a].y - pi.y) - Math.hypot(P[b].x - pi.x, P[b].y - pi.y));
    for (let o = 0; o < order.length; o++) {
      const j = order[o], r2 = Math.max(...poly.map((v) => (v.x - pi.x) ** 2 + (v.y - pi.y) ** 2));
      if (0.25 * ((P[j].x - pi.x) ** 2 + (P[j].y - pi.y) ** 2) > r2 + eps) return { steps, skipped: order.length - o };
      const removed = clip(poly, P[j], pi, i);
      poly = clip(poly, pi, P[j], j);
      for (let k = 0; poly.length > 3 && k < poly.length;) { const q = poly[(k + 1) % poly.length]; if (Math.hypot(poly[k].x - q.x, poly[k].y - q.y) <= merge) poly.splice(k, 1); else k++; }
      const cut = removed.length >= 3 && Math.abs(area(removed)) > merge * merge;
      steps.push({ nb: j, poly: poly.slice(), removed: cut ? removed : [], cut });
    }
    return { steps, skipped: 0 };
  }

  // Arêtes d'un ensemble de régions : [[a, b, siteA, siteB]], une par paire de sites
  function voronoiEdgesOf(cells) {
    const seen = new Map();
    cells.forEach((c, i) => c.nb.forEach((j, k) => {
      if (j < 0) return;
      const a = c.poly[k], b = c.poly[(k + 1) % c.poly.length], kk = key(c.site, cells[j].site), len = Math.hypot(a.x - b.x, a.y - b.y);
      const old = seen.get(kk); if (!old || len > old.len) seen.set(kk, { seg: [a, b, c.site, cells[j].site], len });
    }));
    return [...seen.values()].map((v) => v.seg);
  }

  // Générateur pseudo-aléatoire reproductible (mulberry32) : même graine, même nuage
  function rng(seed) {
    let a = seed >>> 0;
    return () => { a = (a + 0x6D2B79F5) >>> 0; let t = a; t = Math.imul(t ^ (t >>> 15), t | 1); t ^= t + Math.imul(t ^ (t >>> 7), t | 61); return ((t ^ (t >>> 14)) >>> 0) / 4294967296; };
  }

  // Nuages types. kind, n, seed -> [{x, y}] (sans id)
  function cloud(kind, n, seed) {
    const R = rng(seed), out = [];
    const gauss = () => { let u = 0, v = 0; while (!u) u = R(); while (!v) v = R(); return Math.sqrt(-2 * Math.log(u)) * Math.cos(2 * Math.PI * v); };
    const add = (x, y) => out.push({ x: Math.round(x), y: Math.round(y) });
    switch (kind) {
      case 'disc': for (let i = 0; i < n; i++) { const a = R() * 2 * Math.PI, r = Math.sqrt(R()) * 1300; add(Math.cos(a) * r * 1.4, Math.sin(a) * r * 0.9); } break;
      case 'gauss': for (let i = 0; i < n; i++) add(gauss() * 620, gauss() * 420); break;
      case 'clusters': { const C = [[-900, 400], [800, 500], [0, -600]]; for (let i = 0; i < n; i++) { const [cx, cy] = C[i % 3]; add(cx + gauss() * 230, cy + gauss() * 200); } break; }
      case 'circle': { const o = R() * Math.PI; for (let i = 0; i < n; i++) { const a = o + (i / n) * 2 * Math.PI; add(Math.cos(a) * 1200, Math.sin(a) * 1200); } break; }
      case 'grid': { const c = Math.max(2, Math.round(Math.sqrt(n))); for (let i = 0; i < c; i++) for (let j = 0; j < c; j++) add((i - (c - 1) / 2) * 2600 / c, (j - (c - 1) / 2) * 2000 / c); break; }
      case 'line': { const m = Math.max(2, n - 1); for (let i = 0; i < m; i++) add(-1500 + (i * 3000) / (m - 1), -300 + (i * 600) / (m - 1)); add(200, 700); break; }
      // Cas limites : petits, précis, ceux qui cassent les implémentations naïves
      case 'three': add(-800, -500); add(900, -300); add(100, 800); break;
      case 'square': add(-800, -800); add(800, -800); add(800, 800); add(-800, 800); add(0, 0); break;
      case 'collinear': for (let i = 0; i < Math.max(3, Math.min(n, 12)); i++) add(-1200 + i * 200, -400 + i * 70); break;
      case 'duplicates': for (let i = 0; i < Math.max(4, Math.min(n, 20)); i++) { const a = R() * 2 * Math.PI, r = Math.sqrt(R()) * 1000; add(Math.cos(a) * r, Math.sin(a) * r); } out.push({ ...out[0] }, { ...out[1] }); break;
      case 'vertical': for (let i = 0; i < 6; i++) add(-500, -1000 + i * 400); for (let i = 0; i < 6; i++) add(500, -1000 + i * 400); add(0, 0); break;
      case 'tiny': for (let i = 0; i < Math.max(4, Math.min(n, 30)); i++) out.push({ x: Math.round((R() * 6 - 3) * 100) / 100, y: Math.round((R() * 6 - 3) * 100) / 100 }); break;
    }
    return out;
  }

  // Écarts entre une sortie et la référence (pour le calque « Différences »)
  const pk = (p) => (+p.x).toFixed(2) + ',' + (+p.y).toFixed(2);
  function hullDiff(out, ref) {
    const so = new Set(out.map(pk)), sr = new Set(ref.map(pk));
    return { missing: ref.filter((p) => !so.has(pk(p))), extra: out.filter((p) => !sr.has(pk(p))) };
  }
  function trisDiff(out, ref) {
    const tk = (t) => t.map(pk).sort().join(' ');
    const so = new Set(out.map(tk)), sr = new Set(ref.map(tk));
    return { missing: ref.filter((t) => !so.has(tk(t))), extra: out.filter((t) => !sr.has(tk(t))) };
  }

  // Positions distinctes (les doublons exacts ne comptent qu'une fois)
  function unique(P) { const seen = new Set(); return P.filter((p) => { const k = pk(p); if (seen.has(k)) return false; seen.add(k); return true; }); }

  return { rng, cloud, unique, hullDiff, trisDiff, pk, orient, inCircle, circumcircle, hull, hullWithBoundary, polyArea, triArea, allCollinear, triangulate, delaunay, nonDelaunayEdges, nonEmptyCircles, hasCocircular, voronoiSegments, circleSegments, key, voronoiBounds, voronoiCells, voronoiEdgesOf, voronoiCellSteps };
})();

/* ---------- Vérifications d'un résultat renvoyé par le C++ ---------- */
function runChecks(res, rawPoints, refDelaunay) {
  // Les doublons exacts ne comptent qu'une fois pour les formules (Euler, nombre de sommets...)
  const points = Geo.unique(rawPoints);
  const out = [], n = points.length;
  if (!res || n < 3) return out;
  const add = (ok, label, value, hint) => out.push({ ok, label, value, hint });
  const near = (a, b) => Math.abs(a.x - b.x) < 0.01 && Math.abs(a.y - b.y) < 0.01;
  const H = Geo.hull(points), b = Geo.hullWithBoundary(points).length, collinear = Geo.allCollinear(points);

  const nonFinite = (res.counts && res.counts.nonFinite) || 0;
  if (rawPoints.length !== n) add(null, 'Doublons dans l\'entrée', `${rawPoints.length - n} ignoré${rawPoints.length - n > 1 ? 's' : ''}`, 'Les tests comptent chaque position une seule fois ; la fonction doit supporter les doublons sans planter.');
  if (nonFinite) add(false, 'Coordonnées valides (pas de NaN)', `${nonFinite} invalide${nonFinite > 1 ? 's' : ''}`, 'Une division par zéro ou un pointeur non initialisé a produit NaN ou l\'infini ; remplacé par 0 pour l\'affichage.');

  if (res.kind === 'voronoi') { checkVoronoi(res, points, add, refDelaunay); return out; }

  if (res.kind === 'hull') {
    const hull = res.hull;
    add(hull.length >= 3 || collinear, 'La fonction renvoie un polygone', `${hull.length} sommet${hull.length > 1 ? 's' : ''}`,
        hull.length === 0 ? 'Tableau vide : la fonction est sans doute encore à écrire.' : hull.length < 3 ? 'Moins de 3 sommets pour des points non alignés.' : '');
    if (hull.length >= 3) {
      const keys = hull.map((p) => Geo.pk(p)), dup = keys.length - new Set(keys).size;
      add(dup === 0, 'Aucun sommet en double', dup === 0 ? 'oui' : `${dup} doublon${dup > 1 ? 's' : ''}`, dup ? 'Souvent : la boucle ne s\'arrête pas en revenant au point de départ.' : '');
      const fromInput = hull.every(p => points.some(q => near(p, q)));
      add(fromInput, 'Sommets pris parmi les points d\'entrée', fromInput ? 'oui' : 'non', fromInput ? '' : 'Un sommet ne correspond à aucun point du nuage.');
      let neg = 0, zero = 0;
      hull.forEach((p, i) => { const o = Geo.orient(p, hull[(i+1) % hull.length], hull[(i+2) % hull.length]); if (o < -1e-6) neg++; else if (Math.abs(o) <= 1e-6) zero++; });
      const allCw = hull.every((p, i) => Geo.orient(p, hull[(i+1) % hull.length], hull[(i+2) % hull.length]) < 0);
      add(neg === 0 && zero === 0, 'Convexe, sens trigonométrique', neg === 0 && zero === 0 ? 'oui' : allCw ? 'sens horaire' : `${neg + zero} angle${neg + zero > 1 ? 's' : ''} faux`,
          allCw ? 'Le polygone est convexe mais parcouru dans le sens horaire.' : zero ? 'Des sommets alignés sont restés dans l\'enveloppe.' : '');
      const outside = points.filter(p => !hull.every((a, i) => Geo.orient(a, hull[(i+1) % hull.length], p) >= -1e-6) && !allCw).length;
      add(outside === 0, 'Contient tous les points', outside === 0 ? `${n}/${n}` : `${outside} dehors`, '');
      add(hull.length === H.length, 'Nombre de sommets (référence JS)', `${hull.length} / ${H.length}`, '');
    }
  } else {
    const T = res.tris, c = res.counts || {};
    add(T.length > 0 || collinear, 'La fonction renvoie des faces', `${T.length} face${T.length > 1 ? 's' : ''}`,
        T.length === 0 ? (c.edges ? 'Des arêtes mais aucune face lisible.' : 'Aucune face : la fonction est sans doute encore à écrire.') : '');
    // Tous les pointeurs du graphe : face -> sommet, arête -> sommet, face -> arête, arête -> face
    const badVertex = (c.invalidFaces || 0) + (c.invalidEdges || 0), badLink = c.invalidLinks || 0, invalid = badVertex + badLink;
    if (c.faces || c.edges) add(invalid === 0, 'Pointeurs du graphe d\'incidence valides', invalid === 0 ? 'oui' : `${invalid} invalide${invalid > 1 ? 's' : ''}`,
        invalid === 0 ? 'Sommets, arêtes et faces : chaque pointeur désigne un élément de son tableau.'
          : [badVertex ? `${badVertex} vers un sommet hors de Vertices` : '', badLink ? `${badLink} vers une arête ou une face hors de son tableau` : ''].filter(Boolean).join(', ')
            + '. Souvent : adresse d\'une variable temporaire, ou pointeur gardé avant un Add qui a réalloué le tableau.');
    if (T.length) {
      const degenerate = T.filter(t => Geo.triArea(t) < 1e-6).length;
      add(degenerate === 0, 'Aucun triangle plat', degenerate === 0 ? 'oui' : `${degenerate} plat${degenerate > 1 ? 's' : ''}`, '');
      add(T.length === 2 * n - 2 - b, 'Euler : T = 2n − 2 − b', `${T.length} = ${2 * n - 2 - b}`, 'b = nombre de points sur le bord de l\'enveloppe.');
      const sum = T.reduce((s, t) => s + Geo.triArea(t), 0), area = Geo.polyArea(H);
      const ratio = area ? sum / area : 0;
      add(Math.abs(ratio - 1) < 1e-6, 'Les triangles pavent l\'enveloppe', `${(ratio * 100).toFixed(1).replace('.', ',')} %`,
          ratio > 1 + 1e-6 ? 'Plus de 100 % : des triangles se chevauchent.' : ratio < 1 - 1e-6 ? 'Moins de 100 % : il manque des triangles.' : '');
      if (c.edges) { const E = (3 * T.length + b) / 2; add(c.edges === E, 'Nombre d\'arêtes : (3T + b) / 2', `${c.edges} / ${E}`, ''); }
      if (res.algo === 'delaunay') {
        // Test complet : aucun point strictement dans le cercle circonscrit d'un triangle
        const bad = Geo.nonEmptyCircles(T, points);
        add(bad === 0, 'Critère de Delaunay (cercles vides)', bad === 0 ? 'respecté' : `${bad} triangle${bad > 1 ? 's' : ''}`,
            bad ? 'Un autre point est dans le cercle circonscrit de ces triangles.' : '');
        if (!Geo.hasCocircular(T)) {
          const ref = refDelaunay ? refDelaunay() : Geo.delaunay(points).tris, kk = t => t.map(p => p.x + ',' + p.y).sort().join(' ');
          const set = new Set(ref.map(kk)), same = T.length === ref.length && T.every(t => set.has(kk(t)));
          add(same, 'Identique à la référence JS', same ? 'oui' : 'non', '');
        } else add(null, 'Identique à la référence JS', 'n/a', 'Points cocycliques : plusieurs triangulations de Delaunay sont correctes.');
      }
    }
  }
  return out;
}

/* ---------- Vérifications d'un diagramme de Voronoï renvoyé par le C++ ----------
   Les tests 1 à 5 vérifient la définition elle-même (site le plus proche), sans référence.
   Les suivants comparent avec la référence JS et avec la dualité de Delaunay. */
function checkVoronoi(res, points, add, refDelaunay) {
  const cells = res.cells || [], n = points.length, B = res.bounds;
  add(cells.length > 0, 'La fonction renvoie des régions', `${cells.length} région${cells.length > 1 ? 's' : ''}`,
      cells.length ? '' : 'Aucune région : la fonction est sans doute encore à écrire.');
  if (!cells.length || !B) return;
  const scale = Math.max(B.maxX - B.minX, B.maxY - B.minY), tol = 0.02 + 1e-6 * scale; // JSON arrondi à 0,01 cm
  const bySite = new Map(points.map((p, i) => [Geo.pk(p), i]));

  const unknown = cells.filter((c) => !bySite.has(Geo.pk(c.site))).length;
  const sites = new Set(cells.map((c) => Geo.pk(c.site)));
  add(cells.length === n && sites.size === n && !unknown, 'Une région par site', `${cells.length} / ${n}`,
      unknown ? `${unknown} région(s) pour un site absent de l'entrée.` : sites.size < cells.length ? 'Deux régions pour le même site.' : '');

  let notConvex = 0, siteOutside = 0, wrongNearest = 0, area = 0;
  const nearestDist = (q) => { let best = Infinity; for (const p of points) best = Math.min(best, Math.hypot(q.x - p.x, q.y - p.y)); return best; };
  for (const c of cells) {
    const P = c.poly, m = P.length;
    if (m < 3) { notConvex++; continue; }
    let signed = 0, convex = true;
    for (let k = 0; k < m; k++) {
      const a = P[k], b = P[(k + 1) % m], d = P[(k + 2) % m];
      signed += a.x * b.y - b.x * a.y;
      if (Geo.orient(a, b, d) < -tol * Math.hypot(b.x - a.x, b.y - a.y)) convex = false;
    }
    if (!convex || signed <= 0) notConvex++;
    area += Math.abs(signed) / 2;
    if (!P.every((a, k) => Geo.orient(a, P[(k + 1) % m], c.site) >= -tol * Math.hypot(P[(k + 1) % m].x - a.x, P[(k + 1) % m].y - a.y))) siteOutside++;
    // Définition : tout point de R_i a P_i comme site le plus proche. Testé sur les sommets
    // (à égalité près) et sur le centre de gravité (strictement)
    const own = (q) => Math.hypot(q.x - c.site.x, q.y - c.site.y);
    const g = { x: P.reduce((s, v) => s + v.x, 0) / m, y: P.reduce((s, v) => s + v.y, 0) / m };
    if (P.some((v) => own(v) - nearestDist(v) > tol) || own(g) - nearestDist(g) > tol) wrongNearest++;
  }
  add(notConvex === 0, 'Régions convexes, sens trigonométrique', notConvex ? `${notConvex} fausse${notConvex > 1 ? 's' : ''}` : 'oui',
      notConvex ? 'Une intersection de demi-plans est toujours convexe : erreur de découpe ou d\'orientation.' : '');
  add(siteOutside === 0, 'Chaque site est dans sa région', siteOutside ? `${siteOutside} dehors` : 'oui', siteOutside ? 'Souvent : demi-plan pris du mauvais côté de la médiatrice.' : '');
  add(wrongNearest === 0, 'Le site le plus proche est le bon', wrongNearest ? `${wrongNearest} région${wrongNearest > 1 ? 's' : ''}` : 'oui',
      wrongNearest ? 'Un point de la région est plus près d\'un autre site : un demi-plan manque.' : 'Vérifié sur chaque sommet et chaque centre de gravité.');
  const box = (B.maxX - B.minX) * (B.maxY - B.minY), ratio = box ? area / box : 0;
  add(Math.abs(ratio - 1) < 1e-4, 'Les régions pavent le cadre', `${(ratio * 100).toFixed(2).replace('.', ',')} %`,
      ratio > 1 + 1e-4 ? 'Plus de 100 % : des régions se chevauchent.' : ratio < 1 - 1e-4 ? 'Moins de 100 % : il manque des morceaux.' : '');

  // Référence JS : mêmes paires de voisins (mêmes arêtes)
  const pairKey = (e) => Geo.key(e[2], e[3]);
  const out = new Set((res.vedges || []).map(pairKey));
  const refEdges = Geo.voronoiEdgesOf(Geo.voronoiCells(points, B)), refSet = new Set(refEdges.map(pairKey));
  const missing = [...refSet].filter((k) => !out.has(k)).length, extra = [...out].filter((k) => !refSet.has(k)).length;
  add(missing === 0 && extra === 0, 'Mêmes arêtes que la référence JS', missing || extra ? `${missing} manquante${missing > 1 ? 's' : ''}, ${extra} en trop` : `${out.size} / ${refSet.size}`, '');

  // Dualité avec Delaunay (cours 5) : sommets <-> triangles, arêtes <-> arêtes. À titre indicatif :
  // un sommet hors du cadre ou quatre sites presque cocycliques changent légitimement les nombres.
  if (Geo.allCollinear(points)) {
    add(res.counts.vertices === 0, 'Sites alignés : aucun sommet', `${res.counts.vertices}`, 'Le diagramme est fait de droites parallèles.');
    return;
  }
  const T = refDelaunay ? refDelaunay() : Geo.delaunay(points).tris, b = Geo.hullWithBoundary(points).length;
  // Chaque triangle donne un sommet : le centre de son cercle circonscrit, s'il tombe dans le cadre
  const inside = T.map((t) => Geo.circumcircle(...t)).filter((c) => c && c.x > B.minX && c.x < B.maxX && c.y > B.minY && c.y < B.maxY).length;
  const cocircular = Geo.hasCocircular(T), outside = T.length - inside;
  const v = res.counts.vertices, e = res.counts.edges;
  add(v === inside ? true : cocircular ? null : false, 'Dualité : un sommet par triangle de Delaunay', `${v} / ${inside}`,
      cocircular ? 'Sites cocycliques : plusieurs triangles ont le même centre, donc moins de sommets.'
        : `${T.length} triangles (2n − 2 − b = ${2 * n - 2 - b})${outside ? `, dont ${outside} avec un centre hors du cadre` : ''}.`);
  if (!outside && !cocircular) add(e === 3 * n - 3 - b, 'Dualité : une arête par arête de Delaunay', `${e} / ${3 * n - 3 - b}`, '3n − 3 − b');
}

/* =====================================================================
   Géométrie 3D de référence : nuages, enveloppe convexe, vérifications.
   Repère du cours (main droite, z en haut). Une face [a, b, c] est en sens
   trigonométrique vue de l'extérieur : sa normale (b − a) × (c − a) sort.
   ===================================================================== */
const Geo3 = (() => {
  const sub = (a, b) => ({ x: a.x - b.x, y: a.y - b.y, z: a.z - b.z });
  const dot = (a, b) => a.x * b.x + a.y * b.y + a.z * b.z;
  const cross = (a, b) => ({ x: a.y * b.z - a.z * b.y, y: a.z * b.x - a.x * b.z, z: a.x * b.y - a.y * b.x });
  const len = (a) => Math.sqrt(dot(a, a));
  const normal = (a, b, c) => cross(sub(b, a), sub(c, a));
  const orient = (a, b, c, d) => dot(normal(a, b, c), sub(d, a));
  const pk = (p) => (+p.x).toFixed(2) + ',' + (+p.y).toFixed(2) + ',' + (+p.z).toFixed(2);

  function unique(P) { const seen = new Set(); return P.filter((p) => { const k = pk(p); if (seen.has(k)) return false; seen.add(k); return true; }); }

  function extent(P) {
    if (!P.length) return 1;
    const lo = { x: Infinity, y: Infinity, z: Infinity }, hi = { x: -Infinity, y: -Infinity, z: -Infinity };
    for (const p of P) for (const k of ['x', 'y', 'z']) { lo[k] = Math.min(lo[k], p[k]); hi[k] = Math.max(hi[k], p[k]); }
    return Math.max(1, len(sub(hi, lo)));
  }

  // Nuages types. kind, n, seed -> [{x, y, z}] (sans id), en cm
  function cloud(kind, n, seed) {
    const R = Geo.rng(seed), out = [];
    const gauss = () => { let u = 0, v = 0; while (!u) u = R(); while (!v) v = R(); return Math.sqrt(-2 * Math.log(u)) * Math.cos(2 * Math.PI * v); };
    const add = (x, y, z) => out.push({ x: Math.round(x), y: Math.round(y), z: Math.round(z) });
    const onSphere = (r) => { const z = R() * 2 - 1, a = R() * 2 * Math.PI, s = Math.sqrt(1 - z * z); return [Math.cos(a) * s * r, Math.sin(a) * s * r, z * r]; };
    switch (kind) {
      case 'ball': for (let i = 0; i < n; i++) { const [x, y, z] = onSphere(1200 * Math.cbrt(R())); add(x, y, z); } break;
      case 'sphere': for (let i = 0; i < n; i++) { const [x, y, z] = onSphere(1200); add(x, y, z); } break;
      case 'cube': for (let i = 0; i < n; i++) add((R() - 0.5) * 2000, (R() - 0.5) * 2000, (R() - 0.5) * 2000); break;
      case 'gauss': for (let i = 0; i < n; i++) add(gauss() * 600, gauss() * 450, gauss() * 350); break;
      case 'four': add(-900, -600, -500); add(900, -500, -400); add(0, 900, -450); add(100, 0, 900); break;
      case 'tetra': {
        const C = [[-1000, -700, -600], [1000, -700, -600], [0, 1100, -600], [0, 0, 1100]];
        C.forEach((c) => add(...c));
        for (let i = 4; i < Math.max(8, n); i++) { let a = R(), b = R(), c = R(); if (a + b + c > 1) { a = 1 - a; b = 1 - b; c = 1 - c; if (a + b + c > 1) { const s = a + b + c; a /= s * 1.01; b /= s * 1.01; c /= s * 1.01; } } const d = 1 - a - b - c; add(...[0, 1, 2].map((k) => C[0][k] * d + C[1][k] * a + C[2][k] * b + C[3][k] * c)); }
        break;
      }
      case 'boxgrid': { const c = Math.max(2, Math.min(5, Math.round(Math.cbrt(n)))), s = 1800 / c; for (let i = 0; i <= c; i++) for (let j = 0; j <= c; j++) for (let k = 0; k <= c; k++) if (i === 0 || j === 0 || k === 0 || i === c || j === c || k === c) add((i - c / 2) * s, (j - c / 2) * s, (k - c / 2) * s); break; }
      case 'flat': for (let i = 0; i < Math.max(4, Math.min(n, 40)); i++) { const a = R() * 2 * Math.PI, r = Math.sqrt(R()) * 1200, x = 2 * Math.round(Math.cos(a) * r / 2); out.push({ x, y: Math.round(Math.sin(a) * r * 0.7), z: x / 2 }); } break;
      case 'duplicates': for (let i = 0; i < Math.max(6, Math.min(n, 30)); i++) { const [x, y, z] = onSphere(1000 * Math.cbrt(R())); add(x, y, z); } out.push({ ...out[0] }, { ...out[1] }, { ...out[2] }); break;
    }
    return out;
  }

  // Enveloppe incrémentale : les faces vues par un point sont retirées, l'horizon est relié au point.
  // Renvoie des faces [i, j, k] (indices dans P) orientées vers l'extérieur, ou null si tout est coplanaire.
  function hull(P) {
    const n = P.length;
    if (n < 4) return null;
    const L = extent(P), eps = 1e-9 * L * L * L;
    let i1 = 0, i2 = -1, i3 = -1, best = 0;
    for (let i = 1; i < n; i++) { const d = len(sub(P[i], P[0])); if (d > best) { best = d; i1 = i; } }
    best = 0;
    for (let i = 0; i < n; i++) { const a = len(normal(P[0], P[i1], P[i])); if (a > best) { best = a; i2 = i; } }
    if (i2 < 0 || best <= 1e-9 * L * L) return null;
    best = 0;
    for (let i = 0; i < n; i++) { const v = Math.abs(orient(P[0], P[i1], P[i2], P[i])); if (v > best) { best = v; i3 = i; } }
    if (i3 < 0 || best <= eps) return null;

    const seed = [0, i1, i2, i3], inside = { x: 0, y: 0, z: 0 };
    for (const i of seed) { inside.x += P[i].x / 4; inside.y += P[i].y / 4; inside.z += P[i].z / 4; }
    let faces = [];
    const addFace = (a, b, c) => faces.push(orient(P[a], P[b], P[c], inside) > 0 ? [a, c, b] : [a, b, c]);
    addFace(0, i1, i2); addFace(0, i1, i3); addFace(0, i2, i3); addFace(i1, i2, i3);

    for (let p = 0; p < n; p++) {
      if (seed.includes(p)) continue;
      const seen = faces.filter((f) => orient(P[f[0]], P[f[1]], P[f[2]], P[p]) > eps);
      if (!seen.length) continue;
      const directed = new Set();
      for (const f of seen) for (let e = 0; e < 3; e++) directed.add(f[e] + '>' + f[(e + 1) % 3]);
      const horizon = [];
      for (const f of seen) for (let e = 0; e < 3; e++) { const a = f[e], b = f[(e + 1) % 3]; if (!directed.has(b + '>' + a)) horizon.push([a, b]); }
      const gone = new Set(seen);
      faces = faces.filter((f) => !gone.has(f));
      for (const [a, b] of horizon) faces.push([a, b, p]);
    }
    return faces;
  }

  const vertexSet = (faces) => [...new Set(faces.flat())];
  function edgesOf(faces) {
    const map = new Map();
    faces.forEach((f, fi) => { for (let e = 0; e < 3; e++) { const a = f[e], b = f[(e + 1) % 3], k = a < b ? a + '-' + b : b + '-' + a; (map.get(k) || map.set(k, []).get(k)).push({ fi, a, b }); } });
    return map;
  }

  // Deux faces adjacentes dans un même plan, et le critère de Delaunay 2D pour leur arête commune
  function coplanarPairs(V, faces, L) {
    const out = [];
    for (const list of edgesOf(faces).values()) {
      if (list.length !== 2) continue;
      const [f, g] = [faces[list[0].fi], faces[list[1].fi]];
      const nf = normal(V[f[0]], V[f[1]], V[f[2]]), ng = normal(V[g[0]], V[g[1]], V[g[2]]);
      const lf = len(nf), lg = len(ng);
      const opposite = g.find((i) => !f.includes(i));
      if (opposite === undefined || !lf || !lg || dot(nf, ng) <= 0) continue;
      // Même plan : le sommet opposé est sur le plan de f (distance, pas angle entre normales)
      if (Math.abs(dot(nf, sub(V[opposite], V[f[0]]))) / lf > 1e-9 * L) continue;
      out.push({ f, opposite, empty: !inCircumsphere2D(V[f[0]], V[f[1]], V[f[2]], V[opposite], nf, L) });
    }
    return out;
  }
  function inCircumsphere2D(a, b, c, d, n, L) {
    // Dans le plan de (a, b, c) : base orthonormée (u, v), puis le test du cercle circonscrit 2D
    const u0 = sub(b, a), lu = len(u0), u = { x: u0.x / lu, y: u0.y / lu, z: u0.z / lu };
    const w = cross(n, u), lw = len(w), v = { x: w.x / lw, y: w.y / lw, z: w.z / lw };
    const to2 = (p) => ({ x: dot(sub(p, a), u), y: dot(sub(p, a), v) });
    const A = to2(a), B = to2(b), C = to2(c), D = to2(d);
    const s = Geo.orient(A, B, C) > 0 ? Geo.inCircle(A, B, C, D) : Geo.inCircle(A, C, B, D);
    return s > 1e-9 * L * L * L * L;
  }

  // Partie 2 : flips de Delaunay 2D entre faces voisines d'un même plan (même résultat attendu que ResolveCoplanarFaces)
  function flipCoplanar(V, faces, L) {
    const F = faces.map((f) => f.slice());
    for (let guard = 0; guard < 4 * F.length + 16; guard++) {
      const bad = coplanarPairs(V, F, L).find((p) => !p.empty);
      if (!bad) break;
      const fi = F.findIndex((f) => f === bad.f || (f[0] === bad.f[0] && f[1] === bad.f[1] && f[2] === bad.f[2]));
      const f = F[fi], d = bad.opposite;
      let e = 0;
      while (e < 3 && !F.some((g) => g !== f && g.includes(f[e]) && g.includes(f[(e + 1) % 3]) && g.includes(d))) e++;
      if (e === 3) break;
      const u = f[e], v = f[(e + 1) % 3], w = f[(e + 2) % 3];
      const gi = F.findIndex((g) => g !== f && g.includes(u) && g.includes(v) && g.includes(d));
      F[fi] = [u, d, w];
      F[gi] = [d, v, w];
    }
    return F;
  }

  // Tétraédrisation de Delaunay (Bowyer-Watson, sommet à l'infini), même méthode que UDelaunay3D
  function tetrahedralize(points) {
    const INF = -1, input = points.map((p) => [p.x, p.y, p.z]);

    const sub = (a, b) => [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
    const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
    const cross = (a, b) => [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]];
    // Sommets uniques
    const P = [], remap = [];
    let lo = [Infinity, Infinity, Infinity], hi = [-Infinity, -Infinity, -Infinity];
    for (const p of input) for (let k = 0; k < 3; k++) { lo[k] = Math.min(lo[k], p[k]); hi[k] = Math.max(hi[k], p[k]); }
    const L = Math.max(1e-9, Math.hypot(hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]));
    const mergeTol = 1e-9 * L;
    for (const p of input) {
      let id = P.findIndex((q) => Math.abs(q[0] - p[0]) <= mergeTol && Math.abs(q[1] - p[1]) <= mergeTol && Math.abs(q[2] - p[2]) <= mergeTol);
      if (id < 0) { id = P.length; P.push(p); }
      remap.push(id);
    }
    const orientTol = 1e-12 * L * L * L;
    const orient = (a, b, c, d) => dot(cross(sub(b, a), sub(c, a)), sub(d, a));
    // > 0 : e strictement dans la sphère de (a,b,c,d), tétraèdre orienté positivement
    const inSphere = (a, b, c, d, e) => {
      const r = [a, b, c, d].map((q) => { const v = sub(q, e); return [v[0], v[1], v[2], dot(v, v)]; });
      const det3 = (m0, m1, m2, i, j, k) => m0[i] * (m1[j] * m2[k] - m1[k] * m2[j]) - m0[j] * (m1[i] * m2[k] - m1[k] * m2[i]) + m0[k] * (m1[i] * m2[j] - m1[j] * m2[i]);
      // développement selon la 4e colonne
      const det = -r[0][3] * det3(r[1], r[2], r[3], 0, 1, 2) + r[1][3] * det3(r[0], r[2], r[3], 0, 1, 2) - r[2][3] * det3(r[0], r[1], r[3], 0, 1, 2) + r[3][3] * det3(r[0], r[1], r[2], 0, 1, 2);
      const s = Math.max(...r.map((q) => q[3]));
      return { det: -det, tol: 1e-9 * s * s * Math.sqrt(s) };
    };
    const inCircle3D = (a, b, c, e) => { // e dans le plan de abc : strictement dans le cercle circonscrit
      const ab = sub(b, a), ac = sub(c, a), n = cross(ab, ac), n2 = dot(n, n);
      if (n2 <= 0) return false;
      const t1 = cross(n, ab).map((x) => x * dot(ac, ac)), t2 = cross(ac, n).map((x) => x * dot(ab, ab));
      const cc = [a[0] + (t1[0] + t2[0]) / (2 * n2), a[1] + (t1[1] + t2[1]) / (2 * n2), a[2] + (t1[2] + t2[2]) / (2 * n2)];
      const R2 = dot(sub(a, cc), sub(a, cc)), d2 = dot(sub(e, cc), sub(e, cc));
      return d2 < R2 * (1 - 1e-9);
    };
    const T = []; // {v:[4], n:[4], dead}
    const pos = (i) => P[i];
    const conflict = (t, pi) => {
      const k = t.v.indexOf(INF), e = P[pi];
      if (k < 0) { const r = inSphere(pos(t.v[0]), pos(t.v[1]), pos(t.v[2]), pos(t.v[3]), e); return r.det > r.tol; }
      const q = t.v.map((x) => (x === INF ? e : P[x]));
      const o = orient(q[0], q[1], q[2], q[3]);
      if (o > orientTol) return true;
      if (o < -orientTol) return false;
      const f = t.v.filter((x) => x !== INF);
      return inCircle3D(P[f[0]], P[f[1]], P[f[2]], e);
    };
    // Tétraèdre de départ
    let i1 = -1, i2 = -1, i3 = -1;
    for (let i = 1; i < P.length && i1 < 0; i++) i1 = i;
    for (let i = i1 + 1; i < P.length && i2 < 0; i++) { const c = cross(sub(P[i1], P[0]), sub(P[i], P[0])); if (dot(c, c) > orientTol * orientTol / (L * L)) i2 = i; }
    for (let i = i2 + 1; i2 >= 0 && i < P.length && i3 < 0; i++) if (Math.abs(orient(P[0], P[i1], P[i2], P[i])) > orientTol) i3 = i;
    if (i3 < 0) return { points: P, remap, tets: [], hull: [], inserted: 0, error: 'coplanaires' };
    let base = [0, i1, i2, i3];
    if (orient(P[0], P[i1], P[i2], P[i3]) < 0) base = [0, i2, i1, i3];
    const link = (ids) => {
      const m = new Map();
      for (const id of ids) for (let i = 0; i < 4; i++) {
        const key = T[id].v.filter((_, j) => j !== i).slice().sort((a, b) => a - b).join(',');
        const o = m.get(key);
        if (o) { T[id].n[i] = o[0]; T[o[0]].n[o[1]] = id; m.delete(key); } else m.set(key, [id, i]);
      }
    };
    T.push({ v: base.slice(), n: [-1, -1, -1, -1], dead: false });
    for (let i = 0; i < 4; i++) { const v = base.slice(); v[i] = INF; const a = (i + 1) % 4, b = (i + 2) % 4; [v[a], v[b]] = [v[b], v[a]]; T.push({ v, n: [-1, -1, -1, -1], dead: false }); }
    link([0, 1, 2, 3, 4]);
    const inserted = new Set(base);
    let skipped = 0;
    for (let pi = 0; pi < P.length; pi++) {
      if (inserted.has(pi)) continue;
      let seed = -1;
      for (let t = 0; t < T.length && seed < 0; t++) if (!T[t].dead && conflict(T[t], pi)) seed = t;
      if (seed < 0) { skipped++; continue; }
      const cav = new Set([seed]), stack = [seed];
      while (stack.length) { const t = stack.pop(); for (const n of T[t].n) if (n >= 0 && !cav.has(n) && conflict(T[n], pi)) { cav.add(n); stack.push(n); } }
      const fresh = [];
      for (const t of cav) for (let i = 0; i < 4; i++) {
        const n = T[t].n[i];
        if (cav.has(n)) continue;
        const v = T[t].v.slice(); v[i] = pi;
        const id = T.length; T.push({ v, n: [-1, -1, -1, -1], dead: false }); fresh.push(id);
        T[id].n[i] = n;
        const back = T[n].n.indexOf(t); T[n].n[back] = id;
      }
      for (const t of cav) T[t].dead = true;
      link(fresh);
      inserted.add(pi);
    }
    // Compactage : tétraèdres finis, voisins finis ou -1 (bord)
    const alive = [], idx = new Map();
    T.forEach((t, i) => { if (!t.dead && !t.v.includes(INF)) { idx.set(i, alive.length); alive.push(t); } });
    const tets = alive.map((t) => ({ v: t.v.slice(), n: t.n.map((x) => (idx.has(x) ? idx.get(x) : -1)) }));
    // Extraction : faces sans tétraèdre voisin, orientées vers l'extérieur
    const hull = [];
    for (const t of tets) for (let i = 0; i < 4; i++) {
      if (t.n[i] >= 0) continue;
      let f = t.v.filter((_, j) => j !== i);
      if (orient(P[f[0]], P[f[1]], P[f[2]], P[t.v[i]]) > 0) f = [f[0], f[2], f[1]];
      hull.push(f);
    }
    return { points: P, remap, tets, hull, inserted: inserted.size, skipped };
  }

  return { pk, unique, extent, cloud, hull, vertexSet, edgesOf, coplanarPairs, flipCoplanar, orient, normal, dot, sub, len, tetrahedralize };
})();

/* ---------- Vérifications d'une enveloppe 3D renvoyée par le C++ ---------- */
function runChecks3D(res, rawPoints) {
  const points = Geo3.unique(rawPoints), n = points.length, out = [];
  if (!res || n < 4) return out;
  const add = (ok, label, value, hint) => out.push({ ok, label, value, hint });
  const plural = (k, word) => `${k} ${word}${k > 1 ? 's' : ''}`;
  const c = res.counts || {};

  if (rawPoints.length !== n) add(null, 'Doublons dans l\'entrée', `${rawPoints.length - n} ignoré${rawPoints.length - n > 1 ? 's' : ''}`, 'Les tests comptent chaque position une seule fois ; la fonction doit supporter les doublons sans planter.');
  if (c.nonFinite) add(false, 'Coordonnées valides (pas de NaN)', `${c.nonFinite} invalide${c.nonFinite > 1 ? 's' : ''}`, 'Une division par zéro a produit NaN ou l\'infini ; remplacé par 0 pour l\'affichage.');
  if (!res.available) {
    add(false, 'UConvexHull3D présente dans le projet', 'absente', 'ComputeIncrementalConvexHull3D introuvable : la branche Enzo/Algos3D n\'est pas encore fusionnée, ou ne compile pas.');
    return out;
  }

  const L = Geo3.extent(points), tol = 1e-6 * L, V = res.verts, F = res.faces;
  const refFaces = Geo3.hull(points), flat = !refFaces;
  add(F.length > 0 || flat, 'La fonction renvoie des faces', plural(F.length, 'face'),
      F.length ? '' : flat ? '' : 'Aucune face : la fonction est sans doute encore à écrire.');
  if (flat) { add(null, 'Points tous coplanaires', 'pas de volume', 'Aucune enveloppe 3D possible : la fonction doit s\'arrêter sans planter.'); return out; }
  if (!F.length) return out;

  add(!c.badIndex, 'Indices de sommets valides', c.badIndex ? `${c.badIndex} hors du tableau` : 'oui', c.badIndex ? 'Une face désigne un sommet qui n\'existe pas (tableau compacté sans remettre les indices à jour ?).' : '');
  if (c.deleted) add(false, 'Aucune face supprimée renvoyée', plural(c.deleted, 'face'), 'Des faces marquées bIsDeleted restent dans OutFaces.');

  const fromInput = V.filter((v) => !points.some((p) => Math.abs(p.x - v.x) < 0.01 && Math.abs(p.y - v.y) < 0.01 && Math.abs(p.z - v.z) < 0.01)).length;
  add(fromInput === 0, 'Sommets pris parmi les points d\'entrée', fromInput ? `${fromInput} inconnu${fromInput > 1 ? 's' : ''}` : 'oui', '');

  const flatFaces = F.filter((f) => Geo3.len(Geo3.normal(V[f[0]], V[f[1]], V[f[2]])) <= tol * L).length;
  add(flatFaces === 0, 'Aucune face plate', flatFaces ? plural(flatFaces, 'face') : 'oui', flatFaces ? 'Trois sommets confondus ou alignés.' : '');

  const edges = Geo3.edgesOf(F);
  let open = 0, wrongWay = 0;
  for (const list of edges.values()) {
    if (list.length !== 2) { open++; continue; }
    if (list[0].a === list[1].a) wrongWay++;
  }
  add(open === 0, 'Surface fermée : 2 faces par arête', open ? plural(open, 'arête') : 'oui', open ? 'Un trou ou une face en double : l\'horizon n\'a pas été entièrement reconnecté.' : '');
  add(wrongWay === 0, 'Orientation cohérente des faces', wrongWay ? plural(wrongWay, 'arête') : 'oui', wrongWay ? 'Deux faces voisines parcourent leur arête commune dans le même sens.' : '');

  const used = Geo3.vertexSet(F), center = used.reduce((s, i) => ({ x: s.x + V[i].x / used.length, y: s.y + V[i].y / used.length, z: s.z + V[i].z / used.length }), { x: 0, y: 0, z: 0 });
  const inward = F.filter((f) => Geo3.orient(V[f[0]], V[f[1]], V[f[2]], center) > 0).length;
  add(inward === 0, 'Normales vers l\'extérieur', inward ? plural(inward, 'face') : 'oui', inward ? 'Sommets dans le sens horaire vu de l\'extérieur.' : '');

  let outside = 0;
  for (const p of points) {
    if (F.some((f) => { const nrm = Geo3.normal(V[f[0]], V[f[1]], V[f[2]]), l = Geo3.len(nrm); return l > 0 && Geo3.dot(nrm, Geo3.sub(p, V[f[0]])) / l > tol; })) outside++;
  }
  add(outside === 0, 'Convexe et contient tous les points', outside ? `${outside} dehors` : `${n}/${n}`, outside ? 'Un point est devant une face : il manque des faces, ou une face vue n\'a pas été retirée.' : '');

  const E = edges.size;
  add(used.length - E + F.length === 2, 'Euler : S − A + F = 2', `${used.length} − ${E} + ${F.length} = ${used.length - E + F.length}`, '');
  add(F.length === 2 * used.length - 4, 'Triangles : F = 2S − 4', `${F.length} = ${2 * used.length - 4}`, '');
  if (c.edges && res.kind !== 'tet3d') add(c.edges === E, 'Arêtes renvoyées = arêtes des faces', `${c.edges} / ${E}`, c.edges > E ? 'Des arêtes sans face restent dans OutEdges.' : '');

  const refVerts = Geo3.vertexSet(refFaces).map((i) => Geo3.pk(points[i])), outKeys = new Set(used.map((i) => Geo3.pk(V[i])));
  const missing = refVerts.filter((k) => !outKeys.has(k)).length;
  add(missing === 0, 'Tous les sommets extrêmes (référence JS)', missing ? `${missing} manquant${missing > 1 ? 's' : ''}` : `${refVerts.length} / ${refVerts.length}`, missing ? 'Un point hors de l\'enveloppe n\'a pas été inséré.' : '');
  const refPlanes = refFaces.map((f) => { const nrm = Geo3.normal(points[f[0]], points[f[1]], points[f[2]]), l = Geo3.len(nrm); return { nrm, l, a: points[f[0]] }; });
  const inner = used.filter((i) => refPlanes.every((pl) => Geo3.dot(pl.nrm, Geo3.sub(V[i], pl.a)) / pl.l < -tol)).length;
  add(inner === 0, 'Aucun sommet intérieur', inner ? plural(inner, 'sommet') : 'oui', inner ? 'Un point à l\'intérieur du volume a été gardé comme sommet.' : '');

  const pairs = Geo3.coplanarPairs(V, F, L);
  if (res.coplanar) {
    const bad = pairs.filter((p) => !p.empty).length;
    add(bad === 0, 'Faces coplanaires : critère de Delaunay 2D', pairs.length ? (bad ? `${bad} / ${pairs.length} paires` : `${pairs.length} paire${pairs.length > 1 ? 's' : ''} conformes`) : 'aucune paire',
        bad ? 'Le sommet opposé est dans le cercle circonscrit : l\'arête aurait dû être flippée.' : '');
  } else if (pairs.length) {
    add(null, 'Paires de faces coplanaires', `${pairs.length}`, 'Activer « Faces coplanaires » (partie 2) pour appeler ResolveCoplanarFaces et vérifier le critère de Delaunay 2D.');
  }
  if (res.kind === 'tet3d') checkTetrahedra(res, points, refFaces, add, plural);
  return out;
}

/* ---------- Vérifications propres à la tétraédrisation de Delaunay (partie 3) ---------- */
function checkTetrahedra(res, points, refFaces, add, plural) {
  const V = res.verts, T = res.tets || [], L = Geo3.extent(points);
  const vol = (a, b, c, d) => Geo3.orient(a, b, c, d) / 6;
  add(T.length > 0, 'La fonction renvoie des tétraèdres', plural(T.length, 'tétraèdre'), T.length ? '' : 'Aucun tétraèdre alors que les points ont un volume.');
  if (!T.length) return;
  const badIdx = T.filter((t) => t.v.some((i) => i < 0 || i >= V.length) || t.n.some((j) => j < -1 || j >= T.length)).length;
  add(badIdx === 0, 'Indices de sommets et de voisins valides', badIdx ? plural(badIdx, 'tétraèdre') : 'oui', '');
  if (badIdx) return;

  const flat = T.filter((t) => vol(V[t.v[0]], V[t.v[1]], V[t.v[2]], V[t.v[3]]) <= 1e-12 * L * L * L).length;
  add(flat === 0, 'Tétraèdres orientés, volume positif', flat ? plural(flat, 'tétraèdre') : 'oui', flat ? 'Un tétraèdre est plat ou retourné : la cavité n\'était pas étoilée depuis le point inséré.' : '');

  let oneWay = 0, wrongFace = 0;
  T.forEach((t, ti) => t.n.forEach((nb, i) => {
    if (nb < 0) return;
    if (!T[nb].n.includes(ti)) { oneWay++; return; }
    const face = t.v.filter((_, j) => j !== i);
    if (!face.every((k) => T[nb].v.includes(k)) || T[nb].v.includes(t.v[i])) wrongFace++;
  }));
  add(oneWay === 0 && wrongFace === 0, 'Adjacence réciproque par face', oneWay || wrongFace ? `${oneWay} à sens unique · ${wrongFace} sans face commune` : 'oui', '');

  const used = new Set(T.flatMap((t) => t.v));
  add(used.size === points.length, 'Tous les points sont des sommets', `${used.size} / ${points.length}`, used.size < points.length ? 'Un point n\'a pas été inséré : aucun tétraèdre trouvé en conflit.' : '');

  // Sphère vide : aucun point strictement dans la sphère circonscrite d'un tétraèdre
  let notEmpty = 0;
  for (const t of T) {
    const [a, b, c, d] = t.v.map((i) => V[i]);
    const A = [Geo3.sub(b, a), Geo3.sub(c, a), Geo3.sub(d, a)].map((q) => [q.x, q.y, q.z]);
    const rhs = A.map((r) => (r[0] * r[0] + r[1] * r[1] + r[2] * r[2]) / 2);
    const cr = (u, w) => [u[1] * w[2] - u[2] * w[1], u[2] * w[0] - u[0] * w[2], u[0] * w[1] - u[1] * w[0]];
    const c12 = cr(A[1], A[2]), c20 = cr(A[2], A[0]), c01 = cr(A[0], A[1]), det = A[0][0] * c12[0] + A[0][1] * c12[1] + A[0][2] * c12[2];
    if (!det) continue;
    const x = [0, 1, 2].map((k) => (rhs[0] * c12[k] + rhs[1] * c20[k] + rhs[2] * c01[k]) / det);
    const center = { x: a.x + x[0], y: a.y + x[1], z: a.z + x[2] }, r2 = x[0] * x[0] + x[1] * x[1] + x[2] * x[2];
    if (points.some((p) => { const q = Geo3.sub(p, center); return Geo3.dot(q, q) < r2 * (1 - 1e-7); })) notEmpty++;
  }
  add(notEmpty === 0, 'Delaunay 3D : sphères circonscrites vides', notEmpty ? `${notEmpty} / ${T.length}` : `${T.length} / ${T.length}`, notEmpty ? 'Un point est dans la sphère d\'un tétraèdre : la cavité de Bowyer-Watson était incomplète.' : '');

  const total = T.reduce((s, t) => s + vol(V[t.v[0]], V[t.v[1]], V[t.v[2]], V[t.v[3]]), 0);
  const origin = { x: 0, y: 0, z: 0 };
  const refVol = refFaces.reduce((s, f) => s + vol(origin, points[f[0]], points[f[1]], points[f[2]]), 0);
  const gap = Math.abs(total - refVol) / Math.max(refVol, 1e-9);
  add(gap < 1e-6, 'Volume total = volume de l\'enveloppe (sans trou ni chevauchement)', `${(100 * total / refVol).toFixed(4)} %`, gap >= 1e-6 ? 'Des tétraèdres se chevauchent ou il manque une région.' : '');

  const single = T.reduce((s, t) => s + t.n.filter((nb) => nb < 0).length, 0);
  add(single === res.faces.length, 'Enveloppe = faces à un seul tétraèdre', `${res.faces.length} / ${single}`, '');
}
