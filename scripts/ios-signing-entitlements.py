"""Select an imported App Store identity and the entitlements used by Podlord."""
import datetime
import hashlib
from pathlib import Path
import plistlib
import sys


profile = plistlib.loads(Path(sys.argv[1]).read_bytes())
team, = profile["TeamIdentifier"]
app_id = team + ".berlin.yuna.podlord"
allowed = profile["Entitlements"]
groups = allowed.get("keychain-access-groups", [])
if (profile["ExpirationDate"] <= datetime.datetime.now(datetime.timezone.utc).replace(tzinfo=None)
        or "ProvisionedDevices" in profile or profile.get("ProvisionsAllDevices")
        or allowed.get("application-identifier") != app_id
        or allowed.get("com.apple.developer.team-identifier") != team
        or allowed.get("get-task-allow") is not False
        or allowed.get("beta-reports-active") is not True
        or not any(group in groups for group in (app_id, team + ".*"))):
    sys.exit("A current Podlord App Store profile is required.")

# security find-identity identifies a certificate by its SHA-1 fingerprint.
certificates = {hashlib.sha1(der).hexdigest().upper() for der in profile["DeveloperCertificates"]}
for line in sys.stdin:
    fields = line.split(maxsplit=2)
    if len(fields) == 3 and fields[2].startswith('"Apple Distribution:') and fields[1] in certificates:
        identity = fields[1]
        break
else:
    sys.exit("The profile does not include the imported Apple Distribution certificate.")

# A provisioning profile is an allowlist. Do not copy its wildcards or unused capabilities.
Path(sys.argv[2]).write_bytes(plistlib.dumps({
    "application-identifier": app_id,
    "com.apple.developer.team-identifier": team,
    "keychain-access-groups": [app_id],
    "get-task-allow": False,
    "beta-reports-active": True,
}))
print(identity)
