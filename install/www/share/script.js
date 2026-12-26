const dropzone = document.querySelector("#dropzone");
const fileInput = document.querySelector("#fileInput");
const status = document.querySelector("#status");

dropzone.addEventListener("click", () => fileInput.click());
dropzone.addEventListener("keydown", event => {
  if (event.key === "Enter" || event.key === " ") fileInput.click();
});

for (const eventName of ["dragenter", "dragover"]) {
  dropzone.addEventListener(eventName, event => {
    event.preventDefault();
    dropzone.classList.add("over");
  });
}

for (const eventName of ["dragleave", "drop"]) {
  dropzone.addEventListener(eventName, event => {
    event.preventDefault();
    dropzone.classList.remove("over");
  });
}

dropzone.addEventListener("drop", event => upload(event.dataTransfer.files));
fileInput.addEventListener("change", () => upload(fileInput.files));

async function upload(files) {
	if (!files.length) return;

	for (const file of files) {
		// Encode the filename so special characters don't break the URL.
		const url = `/uploads/${encodeURIComponent(file.name)}`;
		status.textContent = `Uploading ${file.name}…`;

		try {
			const response = await fetch(url, {
				method: "PUT",
				headers: { "Content-Type": file.type || "application/octet-stream" },
				body: file
			});

			if (!response.ok) throw new Error(`Upload failed (${response.status})`);
		} catch (error) {
			status.textContent = `${file.name}: ${error.message}`;
			return;
		}
	}

	status.textContent = "Upload complete.";
}
