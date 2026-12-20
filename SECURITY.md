# Security Policy

The security and integrity of SMK CTRL Deck are important to us. We encourage users and security researchers to report potential vulnerabilities, suspicious behavior, or security-related concerns.

## Supported Versions

Security updates are provided for actively maintained releases.

| Version | Security Support |
|---|---|
| 5.1.x | Supported |
| 5.0.x | Not supported |
| 4.0.x | Supported |
| Below 4.0 | Not supported |

Support status may change as new versions are released.

## Reporting a Vulnerability

If you discover a potential security vulnerability in SMK CTRL Deck, please report it privately through GitHub's private vulnerability reporting feature, if available.

Please do not publicly disclose an unpatched vulnerability through GitHub Issues or public discussions.

When submitting a report, include:

- A description of the suspected vulnerability.
- The affected version.
- Steps to reproduce the issue.
- Relevant logs, screenshots, or proof-of-concept details.
- Any potential impact you have identified.

We will review submitted reports and communicate with the reporter regarding validation, remediation, and disclosure.

## Installer Security and Windows SmartScreen

Some SMK CTRL Deck installers or included utilities may not currently carry a Microsoft-trusted code-signing certificate.

As a result, Windows SmartScreen or Windows Defender may display an "Unknown Publisher" warning or another security notification during installation.

This warning can occur because the installer is unsigned or does not yet have sufficient application reputation. It does not, by itself, establish that the installer is malicious.

For your protection:

- Download installers only from the official SMK CTRL Deck GitHub repository and its Releases section.
- Check that the downloaded file corresponds to the published release.
- Scan downloaded files with Windows Security or another trusted antivirus solution.
- Do not install files obtained from unofficial mirrors or unknown third parties.
- Do not disable antivirus or other Windows security protections to install the software.

We intend to improve installer authenticity and distribution security as the project evolves, including evaluating trusted code-signing options.

## Software Integrity

We aim to distribute authentic, unmodified SMK CTRL Deck releases through our official GitHub repository.

If you encounter a suspicious installer, unexpected behavior, or a file that appears to have been modified, please report it through the repository's official channels.

## Security Updates

Security-related fixes and important notices will be communicated through the repository's official release notes and GitHub Security Advisories when appropriate.

Thank you for helping us maintain a safer and more reliable SMK CTRL Deck.
