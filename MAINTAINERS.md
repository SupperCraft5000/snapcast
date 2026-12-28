# Maintainers

[Deutsch](doc/maintainers.de.md)

This applies to the [fork of SupperCraft5000](https://github.com/SupperCraft5000/snapcast), not to the original project.

| Name | Task |
|---|---|
| [@SupperCraft5000](https://github.com/SupperCraft5000) | Owner, releases |
| **You?** | see below |

## Maintainers wanted

At the moment this fork depends on one person. We are looking for people who would like to help regularly, for example with

- reviewing and testing pull requests
- testing packages on real devices (Debian, Ubuntu, Raspberry Pi, Windows)
- answering issues
- C++, Python or the [web interface](https://github.com/SupperCraft5000/snapweb)

You don't need to know everything. Please open an [issue](https://github.com/SupperCraft5000/snapcast/issues) and tell us what you would like to do.

How to become a maintainer:

1. Help with a few pull requests, reviews or tests first.
2. After that you can get the right to review and merge. Rights are given step by step and only as far as they are needed.
3. Two-factor authentication is required for your GitHub account.
4. Rights that are not used for six months are removed. You can get them back at any time.

## Rules for all code

Nobody should be able to add malicious code unnoticed. That's why these rules apply to **everybody, including maintainers**:

1. **Only with a pull request.** Nobody pushes directly to `develop`.
2. **Four eyes.** Somebody other than the author has to review and approve the change. New commits need a new approval.
3. **All checks have to pass:** the [tests](.github/workflows/test.yml) with memory checks, and the [security check](.github/workflows/security.yml), which searches for known kinds of vulnerabilities.
4. **Sensitive parts need the approval of the owner:** build instructions, packages, installation scripts, plug-ins, and login and permissions. See [CODEOWNERS](.github/CODEOWNERS).
5. **Everything has to be readable.** Only text and images are allowed. Programs, libraries, archives and hidden characters are [rejected automatically](.github/check_files.py), before anything else is checked for security problems. Obfuscated code is not accepted. New dependencies and downloads need a reason and a fixed version.
6. **Releases are only built by GitHub** from the reviewed code, never on a private computer. Checksums are published with each release.

**Exception:** As long as there is only one maintainer, nobody else can approve their changes. Until then, the owner may merge without a second person. This exception ends with the second maintainer.

Automatic checks find many mistakes, but not every hidden attack. The review by a second person is therefore the most important rule.

AI tools follow the same rules, the short version for them is in [AGENTS.md](AGENTS.md).

### What to look for in a review

- Does the change do only what the description says?
- Are there new network connections, downloads, started programs or file accesses? Are they needed?
- Is data from the network checked before it's used?
- Are build instructions or tests changed or switched off?
- If something is unclear: ask, and don't approve it.

## Credit for the work of others

If code, ideas or reports of other people are used, this has to be visible, also when the code was changed or written anew:

| What was used | Commit | Pull request |
|---|---|---|
| Code, unchanged or slightly adapted | Keep the author (`git cherry-pick`), put own changes into a separate commit | Link the original pull request and the author |
| Code, rewritten on the basis of somebody's work | `Co-authored-by: Name <email>` and "Based on PR #…" | Link the original pull request and the author |
| An idea, a report or the cause of a problem | `Reported-by: Name` or a sentence with the name, and the issue number | Link the issue and the person |

- For `Co-authored-by`, use the email address of the original commit or the noreply address of the GitHub account. Never publish a private address that isn't public already.
- Don't add anybody as co-author who didn't write any of the code.
- Check that the license of the code is compatible with the [GPL-3.0](LICENSE) and keep existing copyright notices.
- Add the person and the link to the contributors in the [README](README.md) and in [doc/fork.de.md](doc/fork.de.md), and the number of the issue or pull request to the [changelog](changelog.md).

## Changes of the web interface

The web interface is developed in its own repository: [SupperCraft5000/snapweb](https://github.com/SupperCraft5000/snapweb), branch `eigener-release`. If a function of the server needs a change in the web interface:

1. Make the change there with its own pull request, not in this repository, and link both pull requests to each other.
2. The packages contain a fixed version of the web interface. After the change is merged there, enter the new commit as `SNAPWEB_COMMIT` in [debian.yml](.github/workflows/debian.yml), otherwise the packages don't contain it.
3. Server and web interface can have different versions. The old web interface has to keep working with the new server, and the other way round.

## Reporting a vulnerability

Please don't open a public issue, see [SECURITY.md](SECURITY.md).
