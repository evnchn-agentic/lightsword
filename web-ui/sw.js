// Caches the whole Linux page, so it opens with no network after the first visit.
// Paths are relative: the page also has to work from a subfolder such as /lightsword/web-ui/.
const CACHE_NAME = 'lightsword-v2';
const ASSETS = ['./', 'index.html', 'linux.html', 'manifest.json', 'v86/libv86.js', 'v86/v86.wasm',
                'v86/seabios.bin', 'v86/vgabios.bin', 'v86/linux.iso'];

self.addEventListener('install', e => {
    e.waitUntil(caches.open(CACHE_NAME).then(c => c.addAll(ASSETS)));
    self.skipWaiting();
});

self.addEventListener('activate', e => {
    e.waitUntil(caches.keys()
        .then(keys => Promise.all(keys.filter(k => k.startsWith('lightsword-') && k !== CACHE_NAME).map(k => caches.delete(k))))
        .then(() => self.clients.claim()));
});

self.addEventListener('fetch', e => {
    if (e.request.method !== 'GET') return;
    // The emulator files are 10 MB and never change within a version: cache first. Pages: network first.
    e.respondWith(e.request.url.includes('/v86/')
        ? caches.match(e.request).then(hit => hit || fetch(e.request))
        : fetch(e.request).catch(() => caches.match(e.request)));
});
