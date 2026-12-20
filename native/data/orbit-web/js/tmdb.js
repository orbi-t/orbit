/* TMDB data layer for ORBIT. Exposes ORBIT.tmdb. */
(function () {
  const C = ORBIT.config;
  const memo = new Map();

  async function get(path, params = {}) {
    const url = new URL(C.apiBase + path);
    url.searchParams.set("api_key", C.tmdbKey);
    url.searchParams.set("language", C.language);
    for (const [k, v] of Object.entries(params)) url.searchParams.set(k, v);
    const key = url.toString();
    if (memo.has(key)) return memo.get(key);
    const res = await fetch(key);
    if (!res.ok) throw new Error("TMDB " + res.status);
    const data = await res.json();
    memo.set(key, data);
    return data;
  }

  // Turns a raw TMDB movie or TV item into the shape the UI uses.
  function norm(x, forceType) {
    const type = forceType || (x.media_type === "tv" || x.first_air_date ? "tv" : "movie");
    return {
      key: type + ":" + x.id,
      id: x.id,
      type,
      title: x.title || x.name || x.original_title || x.original_name || "",
      overview: x.overview || "",
      poster: x.poster_path || null,
      backdrop: x.backdrop_path || null,
      year: (x.release_date || x.first_air_date || "").slice(0, 4),
      rating: x.vote_average ? x.vote_average.toFixed(1) : "—"
    };
  }

  const usable = x => x.backdrop_path || x.poster_path;
  const img = (path, size) => (path ? C.imageBase + size + path : "");

  ORBIT.tmdb = {
    img,
    norm,

    // Generic list: returns normalized items that have artwork.
    section: (path, forceType, limit = 14) =>
      get(path).then(d => d.results.filter(usable).slice(0, limit).map(x => norm(x, forceType))),

    discover: (type, genreId) =>
      get(`/discover/${type}`, { with_genres: genreId, sort_by: "popularity.desc", include_adult: "false" })
        .then(d => d.results.filter(usable).slice(0, 30).map(x => norm(x, type))),

    hero: () =>
      get("/trending/all/week").then(d => d.results.filter(x => x.backdrop_path).slice(0, 5).map(x => norm(x))),

    search: query =>
      get("/search/multi", { query, include_adult: "false" }).then(d =>
        d.results.filter(x => (x.media_type === "movie" || x.media_type === "tv") && usable(x)).map(x => norm(x))),

    // Full details plus YouTube trailer key (if any).
    details: async (type, id) => {
      const d = await get(`/${type}/${id}`, { append_to_response: "videos" });
      const vids = (d.videos && d.videos.results) || [];
      const yt = vids.find(v => v.site === "YouTube" && v.type === "Trailer") || vids.find(v => v.site === "YouTube");
      return {
        item: norm({ ...d, media_type: type }, type),
        runtime: type === "movie" ? (d.runtime ? d.runtime + " دقيقة" : "") : (d.number_of_seasons ? d.number_of_seasons + " مواسم" : ""),
        genres: (d.genres || []).map(g => g.name).join("، "),
        trailer: yt ? yt.key : ""
      };
    }
  };
})();
