import pathlib
import subprocess
import time

ROOT = pathlib.Path(__file__).parent / "HW3"
NO_WINDOW = getattr(subprocess, "CREATE_NO_WINDOW", 0)


def run_pair(folder, port, user_input):
    cwd = ROOT / folder
    server = subprocess.Popen(
        [str(cwd / "server.exe"), str(port)],
        cwd=cwd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        creationflags=NO_WINDOW,
    )
    try:
        time.sleep(0.25)
        client = subprocess.run(
            [str(cwd / "client.exe"), "127.0.0.1", str(port)],
            cwd=cwd,
            input=user_input,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            timeout=15,
            creationflags=NO_WINDOW,
        )
        assert client.returncode == 0, client.stdout
    finally:
        server.terminate()
        server_output = server.communicate(timeout=5)[0]
    return client.stdout, server_output


client1, server1 = run_pair(
    "Bai1", 15501,
    "1a2b3cd\nLeQuangLoi20235767\n123\nabcd\nAb15CD$\n\n",
)
for expected in [
    "123\nabcd",
    "20235767\nLeQuangLoi",
    "Input string (empty to quit): 123",
    "Input string (empty to quit): abcd",
    "Input string (empty to quit): Error",
]:
    assert expected in client1, (expected, client1)
for expected in ["1a2b3cd", "LeQuangLoi20235767", "Ab15CD$"]:
    assert expected in server1, (expected, server1)

client2, server2 = run_pair(
    "Bai2", 15502,
    "dns.google\n8.8.8.8\nlequangloi-20235767.invalid\n259.12.34.12\n1.2.3\n\n",
)
for expected in [
    "Official IP:",
    "Official name: dns.google",
    "Not found information",
    "IP Address is invalid",
]:
    assert expected in client2, (expected, client2)
for expected in ["dns.google", "8.8.8.8", "lequangloi-20235767.invalid"]:
    assert expected in server2, (expected, server2)

for folder, program, arguments in [
    ("Bai1", "server.exe", []),
    ("Bai1", "server.exe", ["0"]),
    ("Bai1", "client.exe", ["127.0.0.1"]),
    ("Bai1", "client.exe", ["999.1.1.1", "5500"]),
    ("Bai2", "server.exe", ["65536"]),
    ("Bai2", "client.exe", ["127.0.0.1", "abc"]),
]:
    cwd = ROOT / folder
    result = subprocess.run(
        [str(cwd / program), *arguments],
        cwd=cwd,
        stdout=subprocess.PIPE,
        stderr=subprocess.STDOUT,
        text=True,
        timeout=5,
        creationflags=NO_WINDOW,
    )
    assert result.returncode != 0, (folder, program, arguments, result.stdout)

(ROOT / "KET_QUA_BAI1.txt").write_text(
    "CLIENT\n" + client1 + "\nSERVER\n" + server1,
    encoding="utf-8",
)
(ROOT / "KET_QUA_BAI2.txt").write_text(
    "CLIENT\n" + client2 + "\nSERVER\n" + server2,
    encoding="utf-8",
)
print("PASS: Bai 1 UDP client/server")
print("PASS: Bai 2 UDP DNS client/server")
print("PASS: 6 command-line validation cases")
