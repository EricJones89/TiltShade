# TiltShade: GitHub → TestFlight

The [iOS TestFlight workflow](../.github/workflows/testflight.yml) checks gameplay and release configuration, runs Unreal Automation Tool in Shipping/distribution mode, validates the newly generated Xcode archive, and lets Xcode export or upload the signed iOS app to App Store Connect. Xcode manages build numbering on upload. It does not submit the build for public App Store review or automatically assign it to a beta group.

The pipeline is intentionally disabled until the Mac and Apple settings are ready. The existing Linux portable regression workflow continues on push.

## 1. Prepare the Mac once

App Store Connect requires **Xcode 26 or later with the iOS 26 SDK**. TiltShade now targets **Unreal Engine 5.9**, whose supported iOS toolchain is Xcode 26 (26.1.1 recommended). See [Apple's SDK requirement](https://developer.apple.com/support/upcoming-requirements/requirement-20260428a/) and [Epic's 5.9 platform requirements](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-5-9-release-notes?application_version=5.9).

- Install Unreal 5.9 with iOS platform support on a Mac, Xcode 26.1.1 or a compatible later version, and Python 3. Accept Xcode's license and complete its first-launch installation.
- Verify `xcodebuild -version` and `xcrun --sdk iphoneos --show-sdk-version`.
- In Xcode, sign into your Apple Developer account, select your team, and configure the Apple Development signing identity and matching development provisioning capabilities for the runner account. The archive phase is developer-signed; the export phase uses Xcode's App Store cloud signing with an API key. A first local archive is recommended before unattended CI.
- Make a dedicated GitHub Actions runner on this Mac. Go to [repository runner settings](https://github.com/EricJones89/TiltShade/settings/actions/runners), choose **New self-hosted runner**, select macOS and the correct CPU architecture, follow GitHub's registration commands, and add the custom label **tiltshade-ios**. Both Intel and Apple Silicon are routed by the macOS label. Install/run the runner service as the dedicated signing user with access to Xcode and the engine. Use the current registration token GitHub provides; don't commit it.

**Repository security:** TiltShade is currently public. GitHub [recommends against attaching self-hosted runners to public repos](https://docs.github.com/en/actions/reference/security/secure-use#hardening-for-self-hosted-runners) because public forks can attempt to execute untrusted workflow code on the runner. The release workflow runs only from main, never on PRs. The recommended setup is to make the repository private first and protect main. Do not connect a personal everyday Mac to a public repository. If keeping the repo public, use a dedicated, isolated, tightly restricted runner without personal files, and explicitly set `IOS_ISOLATED_PUBLIC_RUNNER=true` only after you accept and address that risk. Public runs retain signing logs and exported IPAs on the runner instead of publishing them as actions artifacts.

## 2. Set up the Apple app record

In [Apple Developer](https://developer.apple.com/account/), create/register the explicit App ID and note your Team ID. Create the TiltShade iOS app at [App Store Connect](https://appstoreconnect.apple.com/apps). The bundle identifier must match exactly, including case; a reverse-domain example is `com.yourcompany.TiltShade`. Do not use the example as your actual identifier.

In [Users and Access → Integrations](https://appstoreconnect.apple.com/access/integrations/api), generate an App Store Connect **team** API key with permissions to upload builds and cloud-sign distribution certificates. Use the least-privileged role that has those permissions for your team (the account holder/admin can grant distribution-certificate access). Record its Key ID, Issuer ID and downloaded `.p8`. Never commit or send the key in chat. Apple permits downloading it only once.

For background, see [Apple's API keys](https://developer.apple.com/help/app-store-connect/get-started/app-store-connect-api) and [Xcode cloud-signing/command-line distribution](https://developer.apple.com/videos/play/wwdc2021/10204/). The app icon should be configured in the Unreal iOS project settings (1024×1024 marketing icon and required device sizes); check the Xcode archive's actual icon and metadata before the first upload. Do not modify Apple account details or App Store review settings in CI.

## 3. Configure GitHub

Open [Actions variables](https://github.com/EricJones89/TiltShade/settings/variables/actions) and add:

| Variable | Value |
|---|---|
| `IOS_BUNDLE_ID` | Exact bundle identifier registered with Apple |
| `APPLE_TEAM_ID` | Ten-character Apple Developer Team ID |
| `IOS_MARKETING_VERSION` | For example, `0.1.0` |
| `IOS_UE_ROOT` | Optional. Defaults to `/Users/Shared/Epic Games/UE_5.9` |
| `TESTFLIGHT_ENABLED` | Initially unset; set to `true` only once the runner and Apple settings are ready |
| `IOS_ISOLATED_PUBLIC_RUNNER` | Leave unset for a private repo; set `true` only for a secured isolated public-repo runner as explained above |

Open [Actions secrets](https://github.com/EricJones89/TiltShade/settings/secrets/actions) and add **repository secrets**:

| Secret | Value |
|---|---|
| `ASC_KEY_ID` | App Store Connect team key ID |
| `ASC_ISSUER_ID` | App Store Connect team issuer UUID |
| `ASC_PRIVATE_KEY_B64` | Downloaded .p8 file encoded as single-line base64 |

On a Mac, copy the base64 to your clipboard without printing it:

```bash
base64 -i ~/Downloads/AuthKey_YOURKEYID.p8 | tr -d '\n' | pbcopy
```

Paste directly into the GitHub secret field. The private key is decoded to a permission-restricted temporary file at build time, removed at job exit, and never sent to Unreal or stored in artifacts.

## 4. Test the first build and enable automatic uploads

1. Confirm the runner is online and the App Store Connect entry matches the configured identifier. Set `TESTFLIGHT_ENABLED=true`.
2. Go to [Actions → iOS TestFlight](https://github.com/EricJones89/TiltShade/actions/workflows/testflight.yml), choose **Run workflow**, branch **main**, and set `upload_testflight=false` for a signed IPA export without uploading. The pipeline checks the archive's bundle ID, marketing version and actual iOS SDK before distribution.
3. Once the export is verified, run the workflow again with `upload_testflight=true`. Xcode uploads to TestFlight; Apple still has to process the build. In App Store Connect, complete any export-compliance prompts and add the processed build to the relevant internal/external testing group. Nothing is released to the public App Store automatically.
4. With `TESTFLIGHT_ENABLED=true`, subsequent qualifying main-branch pushes run portable regression tests, build and upload a fresh version to App Store Connect. Runs are serialized to avoid overlapping release operations. To pause automatic builds, unset or set the variable to false. Manual dispatch only works from main.

On private repositories, diagnostic logs and build-only IPAs are retained in GitHub artifacts for seven days. On public isolated runners, those files remain on the Mac in `Saved/TestFlightOutput/<run-id>-<attempt>/`. The runner must be online; it may take time to cook and compile the engine/project.

To run locally on the configured Mac, set the same variables and credentials in the environment securely, then run:

```bash
UPLOAD_TESTFLIGHT=false bash Scripts/package-testflight.sh
```

For development deployment rather than TestFlight, the existing `Scripts/package-ios.sh` script remains separate.

## Validation status

`python3 Tests/test_testflight.py` runs offline tests of config, SDK and archive validation, credential cleanup, and mocked upload/export flows. The Linux game regression suite continues to exercise all 60 maps. A real signed Unreal/Xcode build and App Store Connect upload require your configured Mac and Apple account; they cannot be verified by the portable tests.
