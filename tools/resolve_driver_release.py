#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Select the most recently published driver release and pin its source commit."""
import argparse
import json
import re
import subprocess


def gh(*args):
    return subprocess.check_output(["gh", *args], text=True)


def resolve(repository):
    if not re.fullmatch(r"[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+", repository):
        raise ValueError("Invalid simulation repository")
    endpoint = f"repos/{repository}"
    # /releases/latest excludes prereleases, including our pre1 releases.
    pages = json.loads(gh("api", "--paginate", "--slurp",
                          f"{endpoint}/releases?per_page=100"))
    published = [release for page in pages for release in page
                 if not release["draft"] and release["published_at"]]
    if not published:
        raise ValueError("No published driver release; publish a verified driver draft first")
    # GitHub timestamps are UTC ISO 8601; use publication date, not tag creation.
    release = max(published, key=lambda item: (item["published_at"], item["id"]))
    tag = release["tag_name"]
    if not re.fullmatch(r"v[0-9]+\.[0-9]+\.[0-9]+(?:-pre[0-9]+)?-[0-9]+", tag):
        raise ValueError(f"Unexpected driver release tag: {tag!r}")
    reference = json.loads(gh("api", f"{endpoint}/git/ref/tags/{tag}"))["object"]
    # Our Prepare release workflow creates lightweight tags on tested commits.
    commit = reference["sha"]
    if reference["type"] != "commit" or not re.fullmatch(r"[0-9a-f]{40}", commit):
        raise ValueError("Expected a lightweight driver release tag pointing to a commit")
    provenance = gh("release", "download", tag, "--repo", repository,
                    "--pattern", "source-commit.txt", "--output", "-")
    if provenance.strip() != f"Source commit: {commit}":
        raise ValueError("Driver release source-commit.txt does not match its tag")
    return tag, commit


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repository")
    args = parser.parse_args()
    try:
        tag, commit = resolve(args.repository)
    except (ValueError, KeyError, TypeError, OSError, subprocess.CalledProcessError) as error:
        parser.exit(1, f"Driver release selection failed: {error}\n")
    # Only validated values reach the workflow output.
    print(f"{tag} {commit}")


if __name__ == "__main__":
    main()
