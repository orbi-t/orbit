/* ORBIT configuration. Change settings here only. */
window.ORBIT = window.ORBIT || {};

ORBIT.config = {
  // TMDB v3 API key. Keep this file private: anyone who can open it can read the key.
  tmdbKey: "37da1c8ea261f9d167f7be6382e0fdd2",
  apiBase: "https://api.themoviedb.org/3",
  imageBase: "https://image.tmdb.org/t/p/",
  language: localStorage.getItem("orbit_lang") || "ar-SA",
  listKey: "orbit_list"
};
