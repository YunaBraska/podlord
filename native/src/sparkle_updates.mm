#import <Sparkle/Sparkle.h>

namespace podlord {
bool showSignedUpdate() {
    // Only the final Developer ID bundle contains Sparkle. One controller serves all windows.
    static SPUStandardUpdaterController *controller;
    if (!controller) {
        NSBundle *app = NSBundle.mainBundle;
        if (![app objectForInfoDictionaryKey:@"SUPublicEDKey"]) return false;
        NSURL *url = [app.privateFrameworksURL URLByAppendingPathComponent:@"Sparkle.framework"];
        Class type = [[NSBundle bundleWithURL:url] classNamed:@"SPUStandardUpdaterController"];
        SPUStandardUpdaterController *next = [[type alloc] initWithStartingUpdater:NO
            updaterDelegate:nil userDriverDelegate:nil];
        // ReleaseUpdates owns the weekly check, the cache and the opt-out.
        next.updater.automaticallyChecksForUpdates = NO;
        if (![next.updater startUpdater:nil]) return false;
        controller = next;
    }
    if (!controller.updater.canCheckForUpdates) return controller.updater.sessionInProgress;
    [controller checkForUpdates:nil];
    return true;
}
} // namespace podlord
