"""Exercise simultaneous file transfers and sample real server thread count."""
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import argparse
import json
import re
import subprocess
import threading
import time
import traceback

from integration import Checks, ROOT, expect_error
from protocol import VaultClient


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--server', default='bin/server-simple')
    parser.add_argument('--wsl', action='store_true')
    parser.add_argument('--distro', default='docker-desktop')
    parser.add_argument('--workers', type=int, default=24)
    parser.add_argument('--rounds', type=int, default=5)
    args = parser.parse_args()
    if not 1 <= args.workers <= 32 or not 1 <= args.rounds <= 10:
        parser.error('workers must be 1..32 and rounds 1..10')
    checks = Checks(args)
    result = {'workers': args.workers, 'rounds': args.rounds, 'uploads': 0,
              'downloads': 0, 'server_threads_at_barrier': None, 'passed': False}
    started = time.monotonic()
    clients = []
    barrier = threading.Barrier(args.workers + 1, timeout=90)
    release = threading.Event()
    try:
        checks.start()
        admin = checks.connect()
        admin.register('stress_test', checks.password)
        admin.login('stress_test', checks.password)
        max_name = 'x' * 255
        admin.mkdir('/' + max_name)
        assert max_name in {item['name'] for item in admin.list()['entries']}
        admin.delete('/' + max_name)
        expect_error(3, lambda: admin.mkdir('/' + 'x' * 256))
        result['component_length_255_and_256'] = 'PASS'

        def worker(index):
            client = VaultClient()
            clients.append(client)
            client.connect('localhost', checks.port)
            client.login('stress_test', checks.password)
            barrier.wait()
            if not release.wait(60):
                raise TimeoutError('Main thread did not release workers')
            completed = 0
            try:
                for number in range(args.rounds):
                    payload = (f'client={index},round={number};'.encode() * 8192)[:131072]
                    source = checks.folder / f'stress-{index}-{number}-in.bin'
                    destination = checks.folder / f'stress-{index}-{number}-out.bin'
                    source.write_bytes(payload)
                    remote = f'/stress-{index}-{number}.bin'
                    client.upload(source, remote)
                    client.download(remote, destination)
                    if destination.read_bytes() != payload:
                        raise AssertionError(f'Content mismatch for client {index}, round {number}')
                    client.delete(remote)
                    completed += 1
                return completed
            finally:
                client.close()

        with ThreadPoolExecutor(max_workers=args.workers) as pool:
            futures = [pool.submit(worker, index) for index in range(args.workers)]
            try:
                barrier.wait()
                if args.wsl:
                    server_log = (checks.folder / 'server.log').read_text(errors='replace')
                    matches = re.findall(r'TEST_PID=(\d+)', server_log)
                    if not matches:
                        raise RuntimeError('Server PID was not reported')
                    status = subprocess.check_output(['wsl.exe','-d',args.distro,'--exec','cat',
                                                      f'/proc/{matches[-1]}/status'], text=True)
                    result['server_threads_at_barrier'] = int(re.search(r'^Threads:\s*(\d+)', status, re.M).group(1))
                    if result['server_threads_at_barrier'] < args.workers + 1:
                        raise AssertionError('Fewer server threads than simultaneous connections')
            finally:
                release.set()
            completed = sum(future.result() for future in futures)
        result['uploads'] = result['downloads'] = completed
        result['passed'] = completed == args.workers * args.rounds
        assert result['passed']
        assert admin.list()['entries'] == []
    except Exception:
        result['error'] = traceback.format_exc()
        print(result['error'])
    finally:
        release.set()
        for client in clients:
            client.close()
        checks.stop()
        result['seconds'] = round(time.monotonic() - started, 2)
        result['run'] = str(checks.folder)
        report = ROOT / 'test-results' / 'stress.json'
        report.write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding='utf-8')
        print(json.dumps(result, ensure_ascii=False, indent=2))
        print('Report:', report)
    return 0 if result['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())