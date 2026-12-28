const $ = id => document.getElementById(id);

async function send(action) {
  const path = $("path").value;
  const data = new TextEncoder().encode($("body").value);
  const opts = { method: action, headers: {}, cache: "no-store" };
  if (action === "RANGE") {
    opts.method = "GET";
    opts.headers.Range = "bytes=0-4";
  }
  if (action === "PUT") opts.body = data;
  try {
    if (action === "PATCH") {
      const current = await fetch(path, { cache: "no-store" });
      if (!current.ok) throw new Error(`Read failed (${current.status}). PUT the file first.`);
      const size = (await current.arrayBuffer()).byteLength;
      if (!data.length || data.length > size) throw new Error(`Send 1 to ${size} bytes.`);
      opts.headers["Content-Type"] = "application/octet-stream";
      opts.headers["Content-Range"] = `bytes 0-${data.length - 1}/${size}`;
      opts.body = data;
    }
    const res = await fetch(path, opts);
    const sent = Object.entries(opts.headers).map(([k, v]) => `${k}: ${v}\n`).join("");
    const got = [...res.headers].map(([k, v]) => `${k}: ${v}`).join("\n");
    $("out").textContent = `${opts.method} ${path}\n${sent}\n${res.status} ${res.statusText}\n${got}\n\n${await res.text()}`;
  } catch (e) {
    $("out").textContent = e.message;
  }
}

document.querySelectorAll("button[data-m]").forEach(b => b.addEventListener("click", () => send(b.dataset.m)));
