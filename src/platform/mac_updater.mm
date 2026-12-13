#import <AppKit/AppKit.h>
#import <Sparkle/Sparkle.h>

#include <algorithm>

#include "platform/i18n.h"
#include "platform/mac_updater.h"

@interface CoreDeckUpdateDriver : SPUStandardUserDriver <SPUUpdaterDelegate>
@property(nonatomic, copy) NSString *version;
@property(nonatomic, copy) NSString *downloadURL;
@property(nonatomic, copy) NSString *feedURL;
@property(nonatomic, copy) void (^restartReply)(SPUUserUpdateChoice);
@property(nonatomic, copy) void (^cancelTransfer)(void);
@property(nonatomic) BOOL cancellationRequested;
@property(nonatomic) BOOL restarting;
- (void)cancelPendingUpdate;
@end

@implementation CoreDeckUpdateDriver

- (NSString *)feedURLStringForUpdater:(SPUUpdater *)updater {
  return self.feedURL;
}

- (void)cancelPendingUpdate {
  if (self.cancellationRequested || self.restarting) {
    return;
  }
  self.cancellationRequested = YES;

  auto reply = self.restartReply;
  self.restartReply = nil;
  if (reply) {
    reply(SPUUserUpdateChoiceSkip);
  } else if (auto cancel = self.cancelTransfer) {
    self.cancelTransfer = nil;
    cancel();
  }
}

- (void)showUserInitiatedUpdateCheckWithCancellation:(void (^)(void))cancellation {
  if (self.cancellationRequested) {
    cancellation();
    return;
  }
  self.cancelTransfer = cancellation;
  [super showUserInitiatedUpdateCheckWithCancellation:cancellation];
}

- (void)showUpdateFoundWithAppcastItem:(SUAppcastItem *)item
                                 state:(SPUUserUpdateState *)state
                                 reply:(void (^)(SPUUserUpdateChoice))reply {
  self.cancelTransfer = nil;
  if (self.cancellationRequested) {
    reply(state.stage == SPUUserUpdateStageInstalling ? SPUUserUpdateChoiceSkip
                                                      : SPUUserUpdateChoiceDismiss);
    return;
  }

  if (item.signingValidationStatus ==
          SPUAppcastSigningValidationStatusSucceeded &&
      [item.displayVersionString isEqualToString:self.version] &&
      [item.fileURL.absoluteString isEqualToString:self.downloadURL] &&
      [item.installationType isEqualToString:@"application"] &&
      !item.informationOnlyUpdate) {
    if (state.stage == SPUUserUpdateStageInstalling) {
      [self showReadyToInstallAndRelaunch:reply];
    } else {
      [super dismissUpdateInstallation];
      reply(SPUUserUpdateChoiceInstall);
    }
    return;
  }

  NSError *error = [NSError
      errorWithDomain:@"com.devmuaz.coredeck.updater"
                 code:1
             userInfo:@{
               NSLocalizedDescriptionKey : @(
                   CoreDeck::Platform::Tr("The signed update does not match "
                                          "the requested CoreDeck release."))
             }];
  [super showUpdaterError:error
          acknowledgement:^{
            reply(SPUUserUpdateChoiceDismiss);
          }];
}

- (void)showDownloadInitiatedWithCancellation:(void (^)(void))cancellation {
  if (self.cancellationRequested) {
    cancellation();
    return;
  }
  self.cancelTransfer = cancellation;
  [super showDownloadInitiatedWithCancellation:cancellation];
}

- (void)showDownloadDidStartExtractingUpdate {
  self.cancelTransfer = nil;
  [super showDownloadDidStartExtractingUpdate];
}

- (void)showReadyToInstallAndRelaunch:(void (^)(SPUUserUpdateChoice))reply {
  // Close Sparkle's progress windows and move the restart prompt into the menu
  // bar.
  [super dismissUpdateInstallation];
  if (self.cancellationRequested) {
    reply(SPUUserUpdateChoiceSkip);
    return;
  }
  self.restartReply = reply;
}

- (void)showUpdaterError:(NSError *)error acknowledgement:(void (^)(void))acknowledgement {
  if (self.cancellationRequested) {
    acknowledgement();
    return;
  }
  [super showUpdaterError:error acknowledgement:acknowledgement];
}

- (void)showUpdateNotFoundWithError:(NSError *)error acknowledgement:(void (^)(void))acknowledgement {
  if (self.cancellationRequested) {
    acknowledgement();
    return;
  }
  [super showUpdateNotFoundWithError:error acknowledgement:acknowledgement];
}

- (void)dismissUpdateInstallation {
  self.cancelTransfer = nil;
  self.restartReply = nil;
  self.restarting = NO;
  [super dismissUpdateInstallation];
}

@end

namespace CoreDeck::Platform::MacUpdater {
namespace {
#if defined(__aarch64__)
constexpr const char *ASSET = "coredeck-darwin-arm64";
#else
constexpr const char *ASSET = "coredeck-darwin-x86-64";
#endif
SPUUpdater *g_Updater = nil;
CoreDeckUpdateDriver *g_Driver = nil;
bool g_Enabled = false;

bool IsHomebrewInstall(NSString *bundlePath) {
  NSFileManager *files = NSFileManager.defaultManager;
  NSMutableArray<NSString *> *prefixes =
      [NSMutableArray arrayWithArray:@[ @"/opt/homebrew", @"/usr/local" ]];
  NSString *prefix = NSProcessInfo.processInfo.environment[@"HOMEBREW_PREFIX"];
  if (prefix.isAbsolutePath) {
    [prefixes addObject:prefix];
  }
  NSString *resolvedBundle = bundlePath.stringByResolvingSymlinksInPath;
  for (NSString *brewPrefix in prefixes) {
    NSString *cask =
        [brewPrefix stringByAppendingPathComponent:@"Caskroom/coredeck"];
    if ([resolvedBundle hasPrefix:[cask stringByAppendingString:@"/"]]) {
      return true;
    }
    NSData *receipt = [files
        contentsAtPath:
            [cask stringByAppendingPathComponent:@".metadata/config.json"]];
    if (!receipt) {
      continue;
    }
    id json = [NSJSONSerialization JSONObjectWithData:receipt
                                              options:0
                                                error:nullptr];
    if (![json isKindOfClass:NSDictionary.class]) {
      continue;
    }
    for (NSString *section in @[ @"explicit", @"env", @"default" ]) {
      id settings = json[section];
      id appDir = [settings isKindOfClass:NSDictionary.class]
                      ? settings[@"appdir"]
                      : nil;
      if (![appDir isKindOfClass:NSString.class]) {
        continue;
      }
      NSString *installed = [[appDir stringByExpandingTildeInPath]
          stringByAppendingPathComponent:@"CoreDeck.app"];
      if ([resolvedBundle
              isEqualToString:installed.stringByResolvingSymlinksInPath]) {
        return true;
      }
      break;
    }
  }
  return false;
}

NSString *StableTag(const std::string &tag) {
  NSString *text = [[NSString alloc] initWithBytes:tag.data()
                                            length:tag.size()
                                          encoding:NSUTF8StringEncoding];
  if (!text || [text rangeOfString:@"\\Av[0-9]+\\.[0-9]+\\.[0-9]+\\z"
                           options:NSRegularExpressionSearch]
                       .location == NSNotFound) {
    return nil;
  }
  return text;
}
} // namespace

void SetEnabled(const bool enabled) {
  if (g_Enabled == enabled) {
    return;
  }
  g_Enabled = enabled;
  if (!enabled && IsBusy()) {
    [g_Driver cancelPendingUpdate];
  }
}

bool CanDownload(const std::string &tag, const std::span<const std::string> assets) {
  if (!g_Enabled || !StableTag(tag)) {
    return false;
  }
  const std::string asset = ASSET;
  if (std::ranges::find(assets, asset + ".xml") == assets.end() ||
      std::ranges::find(assets, asset + ".dmg") == assets.end()) {
    return false;
  }
  NSBundle *bundle = NSBundle.mainBundle;
  NSNumber *readOnly = nil;
  return [bundle.bundleURL getResourceValue:&readOnly
                                     forKey:NSURLVolumeIsReadOnlyKey
                                      error:nullptr] &&
         !readOnly.boolValue && !IsHomebrewInstall(bundle.bundlePath);
}

void Download(const std::string &tag, const char *repositoryUrl) {
  NSString *releaseTag = StableTag(tag);
  if (!g_Enabled || IsBusy() || !releaseTag) {
    return;
  }

  const bool startUpdater = g_Updater == nil;
  if (startUpdater) {
    NSBundle *bundle = NSBundle.mainBundle;
    g_Driver =
        [[CoreDeckUpdateDriver alloc] initWithHostBundle:bundle delegate:nil];
    g_Updater = [[SPUUpdater alloc] initWithHostBundle:bundle
                                     applicationBundle:bundle
                                            userDriver:g_Driver
                                              delegate:g_Driver];
    g_Updater.automaticallyChecksForUpdates = NO;
  }

  NSString *baseURL =
      [NSString stringWithFormat:@"%@/releases/download/%@/%s",
                                 @(repositoryUrl), releaseTag, ASSET];
  g_Driver.version = [releaseTag substringFromIndex:1];
  g_Driver.feedURL = [baseURL stringByAppendingString:@".xml"];
  g_Driver.downloadURL = [baseURL stringByAppendingString:@".dmg"];
  g_Driver.cancellationRequested = NO;

  NSError *error = nil;
  if (startUpdater && ![g_Updater startUpdater:&error]) {
    [g_Driver showUpdaterError:error
               acknowledgement:^{
               }];
    g_Updater = nil;
    g_Driver = nil;
    return;
  }
  [g_Updater checkForUpdates];
}

bool IsBusy() { return g_Updater.sessionInProgress; }

bool IsCancelling() { return g_Driver.cancellationRequested && IsBusy(); }

bool IsReadyToRestart() { return g_Enabled && g_Driver.restartReply != nil; }

void Restart() {
  if (!IsReadyToRestart()) {
    return;
  }
  auto reply = g_Driver.restartReply;
  g_Driver.restartReply = nil;
  g_Driver.restarting = YES;
  reply(SPUUserUpdateChoiceInstall);
}

bool IsRestarting() { return g_Driver.restarting; }
} // namespace CoreDeck::Platform::MacUpdater
