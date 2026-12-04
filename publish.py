"""Публикует приватный репозиторий курсового проекта и импортирует список задач."""
import argparse
from pathlib import Path
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parent
NAME = "compiler-key-protection"


def run(*command):
    return subprocess.check_output(command, cwd=ROOT, text=True).strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_mutually_exclusive_group()
    modes.add_argument("--check", action="store_true")
    modes.add_argument("--resume", action="store_true")
    args = parser.parse_args()

    issues = [line.split("|") for line in (ROOT / "issues.tsv").read_text(
        encoding="utf-8"
    ).splitlines()]
    if len(issues) <= 30 or any(len(row) != 4 or not all(row) for row in issues):
        parser.error("Expected more than 30 complete issue rows")
    titles = [f"[{area}] {title}" for area, title, _, _ in issues]
    if len(titles) != len(set(titles)):
        parser.error("Issue titles must be unique")
    if args.check:
        print(f"{len(issues)} unique issues")
        return

    owner = run("gh", "api", "user", "--jq", ".login")
    repo = f"{owner}/{NAME}"
    run("git", "rev-parse", "--verify", "main")
    if not args.resume:
        print(run("gh", "repo", "create", repo, "--private"), flush=True)
    private = run("gh", "repo", "view", repo, "--json", "isPrivate", "--jq", ".isPrivate")
    if private != "true":
        parser.error(f"{repo} must be private")

    run("git", "-c", "credential.helper=", "-c",
        "credential.helper=!gh auth git-credential", "push",
        f"https://github.com/{repo}.git", "main:main")
    query = ("gh", "api", "--paginate", f"repos/{repo}/issues?state=all&per_page=100")
    existing = set(run(*query, "--jq", ".[] | select(.pull_request == null) | .title").splitlines())

    with tempfile.TemporaryDirectory() as folder:
        body = Path(folder) / "body.md"
        for title, (_, _, task, acceptance) in zip(titles, issues):
            if title in existing:
                continue
            body.write_text(f"## Задача\n\n{task}\n\n## Критерий приёмки\n\n- [ ] {acceptance}\n",
                            encoding="utf-8")
            print(run("gh", "issue", "create", "--repo", repo, "--title", title,
                      "--body-file", str(body)), flush=True)

    verified = set(run(*query, "--jq", ".[] | select(.pull_request == null) | .title").splitlines())
    if not set(titles).issubset(verified):
        parser.error("Some issues could not be verified")
    print(f"{len(titles)} issues verified at https://github.com/{repo}/issues")


if __name__ == "__main__":
    main()
