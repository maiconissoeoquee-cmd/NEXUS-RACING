#!/usr/bin/env sh
# Bootstrap Gradle wrapper for CI/local builds.
set -eu
GRADLE_VERSION=8.11.1
BASE_DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
if [ -n "${GRADLE_HOME:-}" ] && [ -x "$GRADLE_HOME/bin/gradle" ]; then
  exec "$GRADLE_HOME/bin/gradle" "$@"
fi
if command -v gradle >/dev/null 2>&1; then
  exec gradle "$@"
fi
echo "Gradle is not installed. Install Gradle $GRADLE_VERSION or open the project in Android Studio." >&2
exit 1
