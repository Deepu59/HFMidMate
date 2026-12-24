function pairFromHash() {
  const hash = window.location.hash.slice(1);

  if (!hash) {
    return;
  }

  const params = new URLSearchParams(hash);
  const token = params.get("token");

  if (!token) {
    return;
  }

  window.localStorage.setItem("token", token);

  params.delete("token");
  const remainingHash = params.toString();
  const cleanUrl =
    window.location.pathname +
    window.location.search +
    (remainingHash ? "#" + remainingHash : "");
  window.history.replaceState(null, "", cleanUrl);

  const message = document.getElementById("msg");
  if (message) {
    message.textContent = "Pill box paired";
  }
}

pairFromHash();
window.addEventListener("hashchange", pairFromHash);
