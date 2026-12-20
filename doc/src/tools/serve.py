"""Serve locally built documentation without HTTP caching."""

import argparse
import http.server
import socket
from contextlib import suppress
from functools import partial


class NoCacheRequestHandler(http.server.SimpleHTTPRequestHandler):
    def send_head(self):
        # Always send the current file, even if the browser cached an earlier build.
        del self.headers['If-Modified-Since']
        return super().send_head()

    def end_headers(self):
        self.send_header('Cache-Control', 'no-store, no-cache, must-revalidate, max-age=0')
        super().end_headers()


class LocalHTTPServer(http.server.ThreadingHTTPServer):
    address_family = socket.AF_INET6

    def server_bind(self):
        with suppress(OSError):
            self.socket.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_V6ONLY, 0)
        super().server_bind()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--directory', required=True)
    parser.add_argument('--bind', default='::')
    parser.add_argument('port', type=int, nargs='?', default=8000)
    args = parser.parse_args()
    handler = partial(NoCacheRequestHandler, directory=args.directory)
    server_class = LocalHTTPServer if ':' in args.bind else http.server.ThreadingHTTPServer
    with server_class((args.bind, args.port), handler) as server:
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass


if __name__ == '__main__':
    main()
