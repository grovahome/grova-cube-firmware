"Identify a running PlatformIO PR check covering this branch push."

import json
import os
from pathlib import Path
import re
import subprocess
import time
from urllib.request import Request, urlopen


def covers_push(run, repo_id, branch, sha):
    if (run["event"] != "pull_request" or run["status"] != "in_progress"
            or run["head_sha"] != sha or run["head_branch"] != branch
            or run["head_repository"]["id"] != repo_id):
        return False
    for pr in run["pull_requests"]:
        head, base = pr["head"], pr["base"]
        if (head["repo"]["id"] != repo_id or base["repo"]["id"] != repo_id
                or head["ref"] != branch or head["sha"] != sha
                or not re.fullmatch("[0-9a-f]{40}", base["sha"])):
            continue
        # PRs test the merge. A diverged base means two different trees.
        if subprocess.run(["git", "merge-base", "--is-ancestor", base["sha"], sha],
                          timeout=5).returncode == 0:
            return True
    return False


def covering_run(env):
    repo_id = int(env["GITHUB_REPOSITORY_ID"])
    branch, sha = env["GITHUB_REF_NAME"], env["GITHUB_SHA"]
    endpoint = (f'{env["GITHUB_API_URL"]}/repos/{env["GITHUB_REPOSITORY"]}'
                f'/actions/workflows/platformio.yml/runs?event=pull_request&head_sha={sha}')
    request = Request(endpoint, headers={"Authorization": "Bearer " + env["GH_TOKEN"]})
    # GitHub can publish the PR event several seconds after the push.
    for delay in (0, 4, 4):
        if delay:
            time.sleep(delay)
        with urlopen(request, timeout=5) as response:
            runs = json.load(response)["workflow_runs"]
        for run in runs:
            if covers_push(run, repo_id, branch, sha):
                return int(run["id"])
    return None


def main():
    try:
        run_id = covering_run(os.environ)
    except (OSError, ValueError, TypeError, KeyError, subprocess.SubprocessError) as error:
        print(f"PR check unavailable ({type(error).__name__}). Keeping full push checks.")
        return
    if not run_id:
        print("No matching PR run in progress. Keeping full push checks.")
        return
    link = f'{os.environ["GITHUB_SERVER_URL"]}/{os.environ["GITHUB_REPOSITORY"]}/actions/runs/{run_id}'
    message = f"Full PlatformIO checks for this push are running in [PR run {run_id}]({link})."
    print(message)
    with Path(os.environ["GITHUB_STEP_SUMMARY"]).open("a", encoding="utf-8") as summary:
        print(message, file=summary)
    with Path(os.environ["GITHUB_OUTPUT"]).open("a", encoding="utf-8") as output:
        print(f"pr_run={run_id}", file=output)


if __name__ == "__main__":
    main()
