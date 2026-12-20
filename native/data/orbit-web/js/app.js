/* ORBIT app. Depends on config.js and tmdb.js. */
(function () {
  const T = ORBIT.tmdb;
  const C = ORBIT.config;
  const $ = s => document.querySelector(s);
  const esc = s => String(s ?? "").replace(/[&<>"']/g, c => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;" }[c]));
  const LS = {
    get: (k, d) => { try { const v = JSON.parse(localStorage.getItem(k)); return v == null ? d : v; } catch { return d; } },
    set: (k, v) => localStorage.setItem(k, JSON.stringify(v))
  };
  const CACHE = {};
  const KEYS = { profile: "orbit_profile", recent: "orbit_recent", searches: "orbit_searches", autoplay: "orbit_autoplay" };

  const ROWS = [
    { title: "الرائج هذا الأسبوع", load: () => T.section("/trending/all/week", null, 14) },
    { title: "الأكثر مشاهدة اليوم", top: true, load: () => T.section("/trending/movie/day", "movie", 10) },
    { title: "أفلام في دور العرض", load: () => T.section("/movie/now_playing", "movie") },
    { title: "مسلسلات شائعة", load: () => T.section("/tv/popular", "tv") },
    { title: "الأعلى تقييماً", load: () => T.section("/movie/top_rated", "movie") }
  ];

  // Genre ids differ between movies and TV on TMDB, so each entry carries both.
  const GENRES = [
    { n: "أكشن", m: 28, t: 10759 },
    { n: "كوميديا", m: 35, t: 35 },
    { n: "دراما", m: 18, t: 18 },
    { n: "خيال علمي", m: 878, t: 10765 },
    { n: "إثارة", m: 53, t: 9648 },
    { n: "رسوم متحركة", m: 16, t: 16 }
  ];

  /* ---------- Cards ---------- */
  function card(it, { rank = 0, poster = false, rm = false } = {}) {
    CACHE[it.key] = it;
    const src = poster ? T.img(it.poster || it.backdrop, it.poster ? "w342" : "w500")
                       : T.img(it.backdrop || it.poster, it.backdrop ? "w780" : "w500");
    const art = `<article class="card focusable ${poster ? "pcard" : ""}" tabindex="0" data-key="${it.key}" aria-label="${esc(it.title)}">
        <div class="art">${src ? `<img loading="lazy" src="${src}" alt="">` : ""}</div>
        <div class="card-title">${esc(it.title)}</div>
        <div class="info"><span class="match">★ ${it.rating}</span><span>${it.year}</span><span>${it.type === "tv" ? "مسلسل" : "فيلم"}</span></div>
      </article>`;
    const rankEl = rank ? `<span class="rank" aria-hidden="true">${rank}</span>` : "";
    const rmEl = rm ? `<button class="rm focusable" data-rm="${it.key}" aria-label="إزالة من القائمة">✕</button>` : "";
    return rm ? `<div class="card-wrap">${art}${rmEl}</div>` : `${rankEl}${art}`;
  }

  const emptyBox = (h, p) => `<div class="empty-box"><h3>${h}</h3><p>${p}</p></div>`;

  /* ---------- Home ---------- */
  let heroList = [], hi = 0, heroTimer = null;

  async function loadHome() {
    $("#rows").innerHTML = ROWS.map(() => `<div class="row"><div class="track"><div class="skel"></div><div class="skel"></div><div class="skel"></div></div></div>`).join("");
    try {
      heroList = await T.hero();
      buildHero();
    } catch {
      $("#rows").innerHTML = `<p class="msg">تعذّر تحميل المحتوى من TMDB. تحقق من الاتصال بالإنترنت.</p>`;
      return;
    }
    const results = await Promise.allSettled(ROWS.map(r => r.load()));
    $("#rows").innerHTML = results.map((res, i) => {
      const items = res.status === "fulfilled" ? res.value : [];
      if (!items.length) return "";
      const row = ROWS[i];
      return `<section class="row ${row.top ? "top" : ""}">
        <h2>${row.title}</h2>
        <div class="wrap">
          <button class="arrow l focusable" data-dir="-1" aria-label="تمرير يسار"><svg viewBox="0 0 24 24"><path d="M15 6l-6 6 6 6"/></svg></button>
          <div class="track">${items.map((it, n) => card(it, { rank: row.top ? n + 1 : 0 })).join("")}</div>
          <button class="arrow r focusable" data-dir="1" aria-label="تمرير يمين"><svg viewBox="0 0 24 24"><path d="M9 6l6 6-6 6"/></svg></button>
        </div>
      </section>`;
    }).join("");
  }

  function buildHero() {
    $("#slides").innerHTML = heroList.map((it, i) =>
      `<div class="slide ${i === 0 ? "on" : ""}"><img src="${T.img(it.backdrop, "original")}" alt=""></div>`).join("");
    $("#dots").innerHTML = heroList.map((it, i) =>
      `<button class="dot focusable" data-i="${i}" aria-label="${esc(it.title)}" aria-current="${i === 0}"></button>`).join("");
    showHero(0);
    clearInterval(heroTimer);
    heroTimer = setInterval(() => showHero((hi + 1) % heroList.length), 9000);
  }

  function showHero(i) {
    if (!heroList.length) return;
    hi = i;
    const it = heroList[i];
    document.querySelectorAll(".slide").forEach((s, j) => s.classList.toggle("on", j === i));
    document.querySelectorAll(".dot").forEach((d, j) => d.setAttribute("aria-current", j === i));
    const copy = $("#hcopy");
    copy.classList.add("fade");
    setTimeout(() => {
      $("#hTitle").textContent = it.title;
      $("#hDesc").textContent = it.overview;
      $("#hMeta").innerHTML = `<span class="match">★ ${it.rating}</span><span>${it.year}</span><span>${it.type === "tv" ? "مسلسل" : "فيلم"}</span>`;
      copy.classList.remove("fade");
    }, 350);
  }

  /* ---------- Search ---------- */
  let segType = "all", activeGenre = null, searchTimer = null;

  const filterType = items => (segType === "all" ? items : items.filter(i => i.type === segType));

  function renderGrid(items, emptyMsg) {
    $("#results").innerHTML = items.length
      ? items.map(it => card(it, { poster: true })).join("")
      : emptyBox("لا شيء هنا", emptyMsg);
  }

  function renderSearchChrome() {
    const recents = LS.get(KEYS.searches, []);
    $("#recent").innerHTML = recents.length
      ? `<span class="chip" style="border-style:dashed">الأخيرة:</span>` + recents.map(q => `<button class="chip focusable" data-q="${esc(q)}">${esc(q)}</button>`).join("")
      : "";
    $("#genreChips").innerHTML = GENRES.map((g, i) =>
      `<button class="chip focusable ${activeGenre === i ? "on" : ""}" data-g="${i}">${g.n}</button>`).join("");
  }

  async function browse() {
    const title = $("#browseTitle");
    try {
      let items;
      if (activeGenre !== null) {
        const g = GENRES[activeGenre];
        title.textContent = g.n;
        const jobs = [];
        if (segType !== "tv") jobs.push(T.discover("movie", g.m));
        if (segType !== "movie") jobs.push(T.discover("tv", g.t));
        items = (await Promise.all(jobs)).flat();
      } else {
        title.textContent = "الرائج اليوم";
        items = filterType(await T.section("/trending/all/day", null, 30));
      }
      renderGrid(items, "جرّب نوعاً آخر أو عبارة مختلفة");
    } catch {
      renderGrid([], "تعذّر تحميل المحتوى الآن");
    }
  }

  async function runSearch(q) {
    $("#browseTitle").textContent = `نتائج: ${q}`;
    try {
      const items = filterType(await T.search(q));
      renderGrid(items, `لا توجد نتائج لـ "${esc(q)}"`);
      const recents = LS.get(KEYS.searches, []).filter(x => x !== q);
      LS.set(KEYS.searches, [q, ...recents].slice(0, 8));
      renderSearchChrome();
    } catch {
      renderGrid([], "تعذّر البحث حالياً");
    }
  }

  function refreshSearch() {
    const q = $("#q").value.trim();
    q ? runSearch(q) : browse();
  }

  $("#q").addEventListener("input", e => {
    const q = e.target.value.trim();
    $("#qClear").hidden = !q;
    activeGenre = null;
    renderSearchChrome();
    clearTimeout(searchTimer);
    searchTimer = setTimeout(refreshSearch, 350);
  });

  $("#qClear").addEventListener("click", () => {
    $("#q").value = "";
    $("#qClear").hidden = true;
    $("#q").focus();
    refreshSearch();
  });

  document.querySelector("#v-search .seg").addEventListener("click", e => {
    const b = e.target.closest("button");
    if (!b) return;
    segType = b.dataset.t;
    document.querySelectorAll("#v-search .seg button").forEach(x => x.setAttribute("aria-pressed", x === b));
    refreshSearch();
  });

  $("#genreChips").addEventListener("click", e => {
    const b = e.target.closest("[data-g]");
    if (!b) return;
    const i = +b.dataset.g;
    activeGenre = activeGenre === i ? null : i;
    $("#q").value = "";
    $("#qClear").hidden = true;
    renderSearchChrome();
    browse();
  });

  $("#recent").addEventListener("click", e => {
    const b = e.target.closest("[data-q]");
    if (!b) return;
    $("#q").value = b.dataset.q;
    $("#qClear").hidden = false;
    activeGenre = null;
    renderSearchChrome();
    runSearch(b.dataset.q);
  });

  /* ---------- Account ---------- */
  const myList = () => LS.get(C.listKey, []);
  const saveList = l => LS.set(C.listKey, l);
  const inList = key => myList().some(x => x.key === key);
  const autoplayOn = () => LS.get(KEYS.autoplay, true);

  function renderAccount() {
    const p = LS.get(KEYS.profile, { name: "" });
    const list = myList();
    const rec = LS.get(KEYS.recent, []);
    const movies = list.filter(x => x.type === "movie").length;
    const rated = list.filter(x => parseFloat(x.rating) > 0);
    const avg = rated.length ? (rated.reduce((s, x) => s + parseFloat(x.rating), 0) / rated.length).toFixed(1) : "—";

    $("#accName").textContent = p.name || "ضيف ORBIT";
    $("#avatarInitial").textContent = (p.name || "ض").charAt(0).toUpperCase();
    $("#accSub").textContent = list.length ? `${list.length} عمل محفوظ في قائمتك` : "ابدأ بإضافة الأعمال التي تعجبك";
    $("#stats").innerHTML = [
      ["في قائمتي", list.length], ["أفلام", movies], ["مسلسلات", list.length - movies], ["متوسط التقييم", avg]
    ].map(([l, v]) => `<div class="stat"><b>${v}</b><span>${l}</span></div>`).join("");

    $("#myList").innerHTML = list.length
      ? list.map(it => card(it, { poster: true, rm: true })).join("")
      : emptyBox("قائمتك فارغة", "أضف أفلاماً ومسلسلات من صفحة التفاصيل لتظهر هنا");
    $("#recentList").innerHTML = rec.length
      ? rec.map(it => card(it, { poster: true })).join("")
      : emptyBox("لم تشاهد شيئاً بعد", "ستظهر هنا الأعمال التي فتحتها مؤخراً");

    $("#pName").value = p.name || "";
    $("#autoBtn").setAttribute("aria-checked", String(autoplayOn()));
    $("#langHint").textContent = C.language === "ar-SA" ? "الحالية: العربية" : "Current: English";
    $("#langBtn").textContent = C.language === "ar-SA" ? "English" : "العربية";
  }

  function toggleList(it) {
    let l = myList();
    if (l.some(x => x.key === it.key)) {
      l = l.filter(x => x.key !== it.key);
      toast("أُزيل من قائمتك");
    } else {
      const { key, id, type, title, overview, poster, backdrop, year, rating } = it;
      l.unshift({ key, id, type, title, overview, poster, backdrop, year, rating });
      toast("أُضيف إلى قائمتك");
    }
    saveList(l);
    syncAddBtn(it.key);
  }

  function syncAddBtn(key) {
    const on = inList(key);
    const b = $("#mAdd");
    b.classList.toggle("on", on);
    b.innerHTML = `<svg viewBox="0 0 24 24" width="22" height="22">${on ? '<path d="M5 12.5 10 17l9-10"/>' : '<path d="M12 5v14M5 12h14"/>'}</svg>`;
  }

  function pushRecent(it) {
    const rec = LS.get(KEYS.recent, []).filter(x => x.key !== it.key);
    const { key, id, type, title, overview, poster, backdrop, year, rating } = it;
    LS.set(KEYS.recent, [{ key, id, type, title, overview, poster, backdrop, year, rating }, ...rec].slice(0, 24));
  }

  /* ---------- Detail sheet & trailer ---------- */
  async function openSheet(key) {
    const [type, id] = key.split(":");
    const cached = CACHE[key];
    $("#modal").classList.add("open");
    $("#mTitle").textContent = cached ? cached.title : "";
    $("#mDesc").textContent = cached ? cached.overview : "";
    $("#mArt").innerHTML = cached && cached.backdrop ? `<img src="${T.img(cached.backdrop, "w1280")}" alt="">` : "";
    $("#mMeta").innerHTML = cached ? `<span class="match">★ ${cached.rating}</span><span>${cached.year}</span>` : "";
    $("#mGenres").textContent = "";
    $("#mPlay").dataset.key = key;
    $("#mPlay").dataset.yt = "";
    syncAddBtn(key);
    $("#mPlay").focus();
    if (cached) pushRecent(cached);
    try {
      const d = await T.details(type, id);
      const it = d.item;
      CACHE[key] = it;
      pushRecent(it);
      $("#mTitle").textContent = it.title;
      $("#mDesc").textContent = it.overview || "";
      $("#mArt").innerHTML = it.backdrop ? `<img src="${T.img(it.backdrop, "w1280")}" alt="">` : "";
      $("#mMeta").innerHTML = `<span class="match">★ ${it.rating}</span><span>${it.year}</span><span>${d.runtime}</span>`;
      $("#mGenres").textContent = d.genres ? "الأنواع: " + d.genres : "";
      $("#mPlay").dataset.yt = d.trailer;
      syncAddBtn(key);
    } catch {
      $("#mDesc").textContent = "تعذّر تحميل التفاصيل.";
    }
  }

  function closeSheet() { $("#modal").classList.remove("open"); }

  function openTrailer(ytKey) {
    const p = $("#player");
    if (ytKey) {
      p.classList.remove("no-trailer");
      $("#trailer").src = `https://www.youtube-nocookie.com/embed/${ytKey}?autoplay=${autoplayOn() ? 1 : 0}&rel=0`;
    } else {
      p.classList.add("no-trailer");
      $("#trailer").src = "";
    }
    p.classList.add("open");
    $("#pClose").focus();
  }

  function closeTrailer() {
    $("#player").classList.remove("open");
    $("#trailer").src = "";
  }

  async function playHero() {
    const it = heroList[hi];
    try { openTrailer((await T.details(it.type, it.id)).trailer); }
    catch { openTrailer(""); }
  }

  /* ---------- Sections & toast ---------- */
  function go(name) {
    document.querySelectorAll(".view").forEach(v => v.classList.toggle("on", v.id === "v-" + name));
    document.querySelectorAll(".rail [data-go]").forEach(b => b.setAttribute("aria-current", b.dataset.go === name));
    if (name === "account") renderAccount();
    if (name === "search") { renderSearchChrome(); browse(); setTimeout(() => $("#q").focus(), 50); }
    else {
      const first = document.querySelector(`#v-${name} .focusable`);
      if (first) first.focus({ preventScroll: true });
    }
    window.scrollTo({ top: 0 });
  }

  function toast(msg) {
    const t = $("#toast");
    t.textContent = msg;
    t.classList.add("show");
    clearTimeout(toast._h);
    toast._h = setTimeout(() => t.classList.remove("show"), 1800);
  }

  /* ---------- Events ---------- */
  document.querySelector(".rail").addEventListener("click", e => {
    const b = e.target.closest("[data-go]");
    if (b) go(b.dataset.go);
  });

  $("#rows").addEventListener("click", e => {
    const arrow = e.target.closest(".arrow");
    if (arrow) {
      const track = arrow.parentElement.querySelector(".track");
      track.scrollBy({ left: Number(arrow.dataset.dir) * track.clientWidth * 0.8, behavior: "smooth" });
      return;
    }
    const c = e.target.closest(".card");
    if (c) openSheet(c.dataset.key);
  });
  $("#results").addEventListener("click", e => { const c = e.target.closest(".card"); if (c) openSheet(c.dataset.key); });
  $("#recentList").addEventListener("click", e => { const c = e.target.closest(".card"); if (c) openSheet(c.dataset.key); });
  $("#myList").addEventListener("click", e => {
    const rm = e.target.closest(".rm");
    if (rm) {
      saveList(myList().filter(x => x.key !== rm.dataset.rm));
      renderAccount();
      toast("أُزيل من قائمتك");
      return;
    }
    const c = e.target.closest(".card");
    if (c) openSheet(c.dataset.key);
  });
  $("#dots").addEventListener("click", e => { const d = e.target.closest(".dot"); if (d) showHero(+d.dataset.i); });

  document.querySelector(".tabs").addEventListener("click", e => {
    const t = e.target.closest(".tab");
    if (!t) return;
    document.querySelectorAll(".tab").forEach(x => x.setAttribute("aria-selected", x === t));
    document.querySelectorAll(".pane").forEach(p => p.classList.toggle("on", p.id === "pane-" + t.dataset.tab));
  });

  $("#pName").addEventListener("change", e => {
    LS.set(KEYS.profile, { name: e.target.value.trim() });
    renderAccount();
    toast("تم حفظ الاسم");
  });
  $("#autoBtn").addEventListener("click", () => {
    LS.set(KEYS.autoplay, !autoplayOn());
    $("#autoBtn").setAttribute("aria-checked", String(autoplayOn()));
  });
  $("#langBtn").addEventListener("click", () => {
    localStorage.setItem("orbit_lang", C.language === "ar-SA" ? "en-US" : "ar-SA");
    location.reload();
  });
  $("#clearBtn").addEventListener("click", () => { saveList([]); renderAccount(); toast("تم مسح القائمة"); });
  $("#resetBtn").addEventListener("click", () => {
    Object.values(KEYS).forEach(k => localStorage.removeItem(k));
    saveList([]);
    renderAccount();
    toast("تمت إعادة الضبط");
  });

  $("#hPlay").addEventListener("click", playHero);
  $("#hInfo").addEventListener("click", () => heroList[hi] && openSheet(heroList[hi].key));
  $("#mPlay").addEventListener("click", () => openTrailer($("#mPlay").dataset.yt || ""));
  $("#mAdd").addEventListener("click", () => {
    const it = CACHE[$("#mPlay").dataset.key];
    if (it) toggleList(it);
  });
  $("#mClose").addEventListener("click", closeSheet);
  $("#modal").addEventListener("click", e => { if (e.target.id === "modal") closeSheet(); });
  $("#pClose").addEventListener("click", closeTrailer);

  /* ---------- D-pad / keyboard ---------- */
  function scope() {
    if ($("#player").classList.contains("open")) return $("#player");
    if ($("#modal").classList.contains("open")) return $("#modal");
    return document;
  }

  function visible(el) {
    if (!el.getClientRects().length) return false;
    const track = el.closest(".track");
    if (!track) return true;
    const a = el.getBoundingClientRect(), b = track.getBoundingClientRect();
    return !(a.right < b.left || a.left > b.right);
  }

  function move(dir) {
    const items = Array.from(scope().querySelectorAll(".focusable")).filter(visible);
    if (!items.length) return;
    const cur = document.activeElement;
    if (!items.includes(cur)) { items[0].focus(); return; }
    const a = cur.getBoundingClientRect();
    const ax = a.left + a.width / 2, ay = a.top + a.height / 2;
    let best = null, bestScore = Infinity;
    for (const el of items) {
      if (el === cur) continue;
      const b = el.getBoundingClientRect();
      const dx = (b.left + b.width / 2) - ax, dy = (b.top + b.height / 2) - ay;
      const horiz = dir === "left" || dir === "right";
      const ok = dir === "right" ? dx > 4 : dir === "left" ? dx < -4 : dir === "down" ? dy > 4 : dy < -4;
      if (!ok) continue;
      const primary = horiz ? Math.abs(dx) : Math.abs(dy);
      const secondary = horiz ? Math.abs(dy) : Math.abs(dx);
      const score = primary + secondary * 2.5;
      if (score < bestScore) { bestScore = score; best = el; }
    }
    if (best) {
      best.focus({ preventScroll: true });
      best.scrollIntoView({ block: "nearest", inline: "nearest", behavior: "smooth" });
    }
  }

  document.addEventListener("keydown", e => {
    if ((e.key === "Escape" || e.key === "Backspace") && $("#player").classList.contains("open")) { e.preventDefault(); closeTrailer(); return; }
    if ((e.key === "Escape" || e.key === "Backspace") && $("#modal").classList.contains("open")) { e.preventDefault(); closeSheet(); return; }
    const active = document.activeElement;
    if (active && (active.tagName === "INPUT") && !["Enter", "Escape", "ArrowDown", "ArrowUp"].includes(e.key)) return;
    const map = { ArrowUp: "up", ArrowDown: "down", ArrowLeft: "left", ArrowRight: "right" };
    if (map[e.key]) { e.preventDefault(); move(map[e.key]); return; }
    if (e.key === "Enter" && active && active.classList.contains("focusable") && active.tagName !== "INPUT") active.click();
  });

  document.addEventListener("focusin", e => {
    if ($("#modal").classList.contains("open") && !$("#modal").contains(e.target)) $("#mPlay").focus();
    if ($("#player").classList.contains("open") && !$("#player").contains(e.target)) $("#pClose").focus();
  });

  /* ---------- Init ---------- */
  $("#langBtn").textContent = C.language === "ar-SA" ? "English" : "العربية";
  loadHome();
  requestAnimationFrame(() => document.querySelector("#v-home .focusable, .rail .focusable")?.focus({ preventScroll: true }));
})();
