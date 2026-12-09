//
// Created by AbdulMuaz Aqeel on 08/12/2026.
//

#import <Cocoa/Cocoa.h>

#include "platform/build_info.h"
#include "platform/system_tray.h"

using CoreDeck::Platform::TrayAction;

@interface CoreDeckTrayDelegate : NSObject <NSApplicationDelegate>
@property(nonatomic, assign) id<NSApplicationDelegate> previousDelegate;
@property(nonatomic, assign) TrayAction action;
@property(nonatomic, assign) BOOL trayVisible;
- (void)restoreWindow:(id)sender;
- (void)quitApplication:(id)sender;
@end

@implementation CoreDeckTrayDelegate
- (BOOL)respondsToSelector:(SEL)selector {
  return [super respondsToSelector:selector] ||
         [self.previousDelegate respondsToSelector:selector];
}

- (id)forwardingTargetForSelector:(SEL)selector {
  if ([self.previousDelegate respondsToSelector:selector]) {
    return self.previousDelegate;
  }
  return [super forwardingTargetForSelector:selector];
}

- (NSApplicationTerminateReply)applicationShouldTerminate:
    (NSApplication *)sender {
  self.action = TrayAction::Quit;
  return NSTerminateCancel;
}

- (BOOL)applicationShouldHandleReopen:(NSApplication *)sender
                    hasVisibleWindows:(BOOL)visible {
  if (self.trayVisible) {
    self.action = TrayAction::Restore;
    return NO;
  }
  if ([self.previousDelegate respondsToSelector:_cmd]) {
    return [self.previousDelegate applicationShouldHandleReopen:sender
                                              hasVisibleWindows:visible];
  }
  return YES;
}

- (void)restoreWindow:(id)sender {
  self.action = TrayAction::Restore;
}

- (void)quitApplication:(id)sender {
  self.action = TrayAction::Quit;
}
@end

namespace CoreDeck::Platform {
namespace {
NSImage *MenuBarIcon() {
  NSImage *const image = [NSImage
       imageWithSize:NSMakeSize(18.0, 18.0)
             flipped:YES
      drawingHandler:^BOOL(NSRect bounds) {
        NSBezierPath *const mark = [NSBezierPath bezierPath];
        [mark moveToPoint:NSMakePoint(3.7, 1.0)];
        [mark lineToPoint:NSMakePoint(10.5, 1.0)];
        [mark lineToPoint:NSMakePoint(7.9, 4.5)];
        [mark lineToPoint:NSMakePoint(5.5, 4.5)];
        [mark lineToPoint:NSMakePoint(5.5, 10.4)];
        [mark lineToPoint:NSMakePoint(7.5, 10.4)];
        [mark lineToPoint:NSMakePoint(7.5, 13.9)];
        [mark lineToPoint:NSMakePoint(3.7, 13.9)];
        [mark curveToPoint:NSMakePoint(2.0, 12.2)
             controlPoint1:NSMakePoint(2.8, 13.9)
             controlPoint2:NSMakePoint(2.0, 13.1)];
        [mark lineToPoint:NSMakePoint(2.0, 2.7)];
        [mark curveToPoint:NSMakePoint(3.7, 1.0)
             controlPoint1:NSMakePoint(2.0, 1.8)
             controlPoint2:NSMakePoint(2.8, 1.0)];
        [mark closePath];

        // The two halves of the CoreDeck mark are rotated copies.
        NSAffineTransform *const transform = [NSAffineTransform transform];
        transform.transformStruct = {
            .m11 = -1.0,
            .m12 = 0.0,
            .m21 = 0.0,
            .m22 = -1.0,
            .tX = NSWidth(bounds),
            .tY = NSHeight(bounds),
        };
        NSBezierPath *const otherHalf = [mark copy];
        [otherHalf transformUsingAffineTransform:transform];
        [mark appendBezierPath:otherHalf];
        [otherHalf release];

        constexpr CGFloat SCALE = 0.875;
        transform.transformStruct = {
            .m11 = SCALE,
            .m12 = 0.0,
            .m21 = 0.0,
            .m22 = SCALE,
            .tX = (1.0 - SCALE) * NSMidX(bounds),
            .tY = (1.0 - SCALE) * NSMidY(bounds),
        };
        [mark transformUsingAffineTransform:transform];

        [[NSColor blackColor] setFill];
        [mark fill];
        return YES;
      }];
  [image setTemplate:YES];
  return image;
}
} // namespace

struct SystemTray::Impl {
  CoreDeckTrayDelegate *Delegate = [[CoreDeckTrayDelegate alloc] init];
  NSStatusItem *Item = nil;
  bool DockIconHidden = false;

  Impl() {
    // GLFW reports Command-Q through the same close flag as the window button.
    Delegate.previousDelegate = NSApp.delegate;
    NSApp.delegate = Delegate;
  }

  Impl(const Impl &) = default;
  Impl(Impl &&) = delete;
  Impl &operator=(const Impl &) = default;
  Impl &operator=(Impl &&) = delete;

  ~Impl() {
    if (NSApp.delegate == Delegate) {
      NSApp.delegate = Delegate.previousDelegate;
    }
    [Delegate release];
  }
};

SystemTray::SystemTray() : m_Impl(std::make_unique<Impl>()) {}

SystemTray::~SystemTray() { Hide(); }

bool SystemTray::Show(const std::string & /*unused*/, const char *restoreLabel,
                      const char *quitLabel) {
  @autoreleasepool {
    Hide();
    m_Impl->Item = [[[NSStatusBar systemStatusBar]
        statusItemWithLength:NSSquareStatusItemLength] retain];
    if (m_Impl->Item.button == nil || !m_Impl->Item.visible) {
      Hide();
      return false;
    }

    m_Impl->Item.button.image = MenuBarIcon();
    m_Impl->Item.button.toolTip =
        [NSString stringWithUTF8String:BuildInfo::TITLE];

    NSMenu *const menu = [[NSMenu alloc] init];
    NSMenuItem *const restore =
        [menu addItemWithTitle:[NSString stringWithUTF8String:restoreLabel]
                        action:@selector(restoreWindow:)
                 keyEquivalent:@""];
    restore.target = m_Impl->Delegate;
    NSMenuItem *const quit =
        [menu addItemWithTitle:[NSString stringWithUTF8String:quitLabel]
                        action:@selector(quitApplication:)
                 keyEquivalent:@""];
    quit.target = m_Impl->Delegate;
    m_Impl->Item.menu = menu;
    [menu release];
    m_Impl->Delegate.trayVisible = YES;

    if (NSApp.activationPolicy == NSApplicationActivationPolicyRegular) {
      m_Impl->DockIconHidden =
          [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    }
    return true;
  }
}

void SystemTray::Hide() {
  if (m_Impl->DockIconHidden &&
      [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular]) {
    m_Impl->DockIconHidden = false;
  }
  if (m_Impl->Item != nil) {
    [[NSStatusBar systemStatusBar] removeStatusItem:m_Impl->Item];
    [m_Impl->Item release];
    m_Impl->Item = nil;
  }
  m_Impl->Delegate.trayVisible = NO;
}

bool SystemTray::IsVisible() const { return m_Impl->Item.visible; }

TrayAction SystemTray::PollAction() {
  const auto action = m_Impl->Delegate.action;
  m_Impl->Delegate.action = TrayAction::None;
  return action;
}
} // namespace CoreDeck::Platform
