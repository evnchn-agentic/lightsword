"""Boots linux.html from a subfolder in WebKit (Safari's engine), then again with the server gone.

    uv run --with playwright python web-ui/test_linux.py     (first time: playwright install webkit)
"""
import contextlib
import functools
import http.server
import pathlib
import threading

from playwright.sync_api import sync_playwright

ROOT = pathlib.Path(__file__).resolve().parent.parent
posts = []


class Handler(http.server.SimpleHTTPRequestHandler):
    def do_POST(self):
        posts.append(self.path)
        self.send_error(404)

    def log_message(self, *args):
        pass


def boot(page):
    page.wait_for_function("document.getElementById('status').textContent.includes('Linux ready')", timeout=60_000)


def type_command(page, line, expected):
    page.fill('#cmd', line)
    page.press('#cmd', 'Enter')
    page.wait_for_function("t => document.getElementById('term').textContent.includes(t)", arg=expected, timeout=15_000)


server = http.server.ThreadingHTTPServer(('127.0.0.1', 0), functools.partial(Handler, directory=ROOT))
threading.Thread(target=server.serve_forever, daemon=True).start()
url = f'http://127.0.0.1:{server.server_port}/web-ui/linux.html'  # a subfolder, as on GitHub Pages

with sync_playwright() as p, contextlib.closing(p.webkit.launch()) as browser:
    page = browser.new_context(viewport={'width': 393, 'height': 760}, has_touch=True, is_mobile=True).new_page()
    page.goto(url)
    boot(page)
    type_command(page, 'echo $((6*7))-$(uname -s)', '42-Linux')
    assert not page.evaluate('document.documentElement.scrollWidth > innerWidth'), 'page is wider than the phone'
    page.wait_for_function('navigator.serviceWorker.controller', timeout=30_000)
    assert not posts, f'page sent data to the server: {posts}'
    print('online: ok')

    server.shutdown()
    server.server_close()
    page.reload()
    boot(page)
    type_command(page, 'echo $((6*7))-offline', '42-offline')
    page.goto(url.replace('linux.html', ''))  # the folder address must open offline too
    assert page.title() == 'LightSword'
    print('offline: ok')
