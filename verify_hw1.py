import pathlib
import re
import shutil
import subprocess
import tempfile

root = pathlib.Path(__file__).parent / 'HW1'
exe = root / 'account_manager.exe'
checks = 0

def run(data, accounts='tungbt 1\nlevn 0\nhungbt 1\n', log_directory=False):
    with tempfile.TemporaryDirectory(dir=root.parent) as temp:
        folder = pathlib.Path(temp)
        shutil.copy2(exe, folder / exe.name)
        if accounts is not None:
            (folder / 'account.txt').write_text(accounts)
        if log_directory:
            (folder / 'log_20235767.txt').mkdir()
        result = subprocess.run([str(folder / exe.name)], input=data,
                                text=True, capture_output=True, cwd=root.parent)
        log = folder / 'log_20235767.txt'
        return result, log.read_text() if log.is_file() else ''

data = (root / 'test_input.txt').read_text()
result, log = run(data)
expected = [(1,'tung','-ERR'), (1,'levn','-ERR'),
            (2,'How are you?','-ERR'), (3,'','-ERR'),
            (1,'tungbt','+OK'), (1,'hungbt','-ERR'),
            (2,'How are you','+OK'), (3,'','+OK'),
            (2,'Bye bye','-ERR'), (3,'','-ERR'), (4,'','+OK')]
lines = log.splitlines()
assert result.returncode == 0 and len(lines) == len(expected)
for line, (choice, value, status) in zip(lines, expected):
    assert re.fullmatch(r'\[\d{2}/\d{2}/\d{4} \d{2}:\d{2}:\d{2}\]'+
                       re.escape(f' $ {choice} $ {value} $ {status}'), line), line
for text in ['Account is not exist', 'Account is banned',
             'You have not logged in.', 'Hello tungbt',
             'You have already logged in', 'Successful post',
             'Successful log out', 'Goodbye!']:
    assert text in result.stdout
(root / 'ket_qua_chay.txt').write_text(result.stdout, encoding='utf-8')
(root / 'log_20235767.txt').write_text(log, encoding='utf-8')
checks += 1

for accounts in [None, 'tungbt x\n', 'tungbt 1 extra\n', 'a'*5000]:
    result, log = run('1\ntungbt\n4\n', accounts)
    assert 'Login failed: account file error' in result.stdout
    assert ' $ 1 $ tungbt $ -ERR' in log
    checks += 1

result, log = run('4\n', log_directory=True)
assert result.returncode != 0 and 'Cannot open log file' in result.stderr
checks += 1

result, log = run('abc\n12\n\n0\n5\n1\ntungbt\n3\n1\nhungbt\n4\n')
assert result.stdout.count('Invalid choice') == 5
assert 'Hello hungbt' in result.stdout and len(log.splitlines()) == 4
checks += 1

result, log = run('1\n' + 'a'*5000 + '\n1\ntungbt\n2\nHello $ World!\n4\n')
assert 'Hello tungbt' in result.stdout and 'Successful post' in result.stdout
assert ' $ 2 $ Hello $ World! $ +OK' in log
checks += 1

result, log = run('1\ntungbt')
assert result.returncode == 0 and 'Hello tungbt' in result.stdout
checks += 1
print(f'PASS: {checks} scenarios, including all 11 sample requests and exact log format.')
