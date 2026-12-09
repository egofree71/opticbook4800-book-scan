# SPDX-License-Identifier: GPL-3.0-or-later
import json
import subprocess
import unittest
from unittest.mock import patch

import resolve_driver_release as driver


REPO = "egofree71/opticbook4800-linux"
SHA = "a" * 40
TAG = "v0.1.0-pre1-4"


def release(tag=TAG, date="2026-12-09T17:00:00Z", draft=False, number=1):
    return {"tag_name": tag, "published_at": date, "draft": draft,
            "prerelease": True, "id": number}


class DriverReleaseTests(unittest.TestCase):
    def responses(self, pages, sha=SHA, kind="commit", provenance=None):
        return [json.dumps(pages), json.dumps({"object": {"type": kind, "sha": sha}}),
                f"Source commit: {SHA}\n" if provenance is None else provenance]

    def test_select_published_prerelease_across_pages(self):
        pages = [[release("v0.1.0-pre1-5", "2026-12-10T10:00:00Z", True, 5),
                  release("v0.1.0-pre1-3", "2026-12-08T17:00:00Z", number=3)],
                 [release(number=4), release("v0.1.0-pre1-6", None, number=6)]]
        with patch.object(driver, "gh", side_effect=self.responses(pages)) as gh:
            self.assertEqual(driver.resolve(REPO), (TAG, SHA))
            self.assertEqual(gh.call_args_list[0].args,
                             ("api", "--paginate", "--slurp", f"repos/{REPO}/releases?per_page=100"))
            self.assertEqual(gh.call_args_list[1].args, ("api", f"repos/{REPO}/git/ref/tags/{TAG}"))
            self.assertEqual(gh.call_args_list[2].args,
                             ("release", "download", TAG, "--repo", REPO,
                              "--pattern", "source-commit.txt", "--output", "-"))

    def test_newest_by_publication_not_tag_version(self):
        pages = [[release("v0.1.0-pre1-5", "2026-12-08T17:00:00Z", number=5), release()]]
        with patch.object(driver, "gh", side_effect=self.responses(pages)):
            self.assertEqual(driver.resolve(REPO), (TAG, SHA))

    def test_no_published_release(self):
        with patch.object(driver, "gh", return_value=json.dumps([[release(draft=True)]])):
            with self.assertRaisesRegex(ValueError, "No published"):
                driver.resolve(REPO)

    def test_moved_tag(self):
        with patch.object(driver, "gh", side_effect=self.responses([[release()]], sha="b" * 40)):
            with self.assertRaisesRegex(ValueError, "does not match"):
                driver.resolve(REPO)

    def test_invalid_commit_or_tag_object(self):
        for sha, kind in [("main", "commit"), (SHA, "tag")]:
            with self.subTest(sha=sha, kind=kind):
                with patch.object(driver, "gh", side_effect=self.responses([[release()]], sha, kind)):
                    with self.assertRaisesRegex(ValueError, "lightweight"):
                        driver.resolve(REPO)

    def test_invalid_tag(self):
        with patch.object(driver, "gh", return_value=json.dumps([[release("main\nref=bad")]])):
            with self.assertRaisesRegex(ValueError, "Unexpected"):
                driver.resolve(REPO)

    def test_invalid_repository(self):
        with patch.object(driver, "gh") as gh:
            with self.assertRaisesRegex(ValueError, "repository"):
                driver.resolve("invalid")
            gh.assert_not_called()

    def test_api_or_asset_failure_does_not_fallback(self):
        failure = subprocess.CalledProcessError(1, "gh")
        for responses in [[failure], self.responses([[release()]])[:2] + [failure]]:
            with self.subTest(responses=responses):
                with patch.object(driver, "gh", side_effect=responses):
                    with self.assertRaises(subprocess.CalledProcessError):
                        driver.resolve(REPO)

    def test_missing_or_wrong_provenance(self):
        for value in ["", "Source commit: " + "b" * 40]:
            with self.subTest(value=value):
                with patch.object(driver, "gh", side_effect=self.responses([[release()]], provenance=value)):
                    with self.assertRaisesRegex(ValueError, "does not match"):
                        driver.resolve(REPO)
