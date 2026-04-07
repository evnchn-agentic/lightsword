const CACHE_NAME = 'lightsword-v1';
const ASSETS = ['/', '/index.html', '/manifest.json'];

self.addEventListener('install', e => {
    e.waitUntil(caches.open(CACHE_NAME).then(c => c.addAll(ASSETS)));
    self.skipWaiting();
});

self.addEventListener('activate', e => {
    e.waitUntil(self.clients.claim());
});

self.addEventListener('fetch', e => {
    // Network-first for dev, cache fallback for offline
    e.respondWith(
        fetch(e.request).catch(() => caches.match(e.request))
    );
});
