#include "MacLoginSession.hpp"

#import <AppKit/AppKit.h>
#import <AuthenticationServices/AuthenticationServices.h>

@interface XLLoginAnchor : NSObject <ASWebAuthenticationPresentationContextProviding>
@property(nonatomic, weak) NSWindow* window;
@end

@implementation XLLoginAnchor
- (ASPresentationAnchor)presentationAnchorForWebAuthenticationSession:(ASWebAuthenticationSession*)session
{
    return self.window;
}
@end

namespace Slic3r::App::Browser {

struct MacLoginSession {
    XLLoginAnchor* anchor = [XLLoginAnchor new];
    ASWebAuthenticationSession* browser = nil;
    std::function<void(std::string)> completion;

    ~MacLoginSession() { [browser cancel]; }
};

std::shared_ptr<MacLoginSession> start_mac_login(
    const std::string& url, std::function<void(std::string)> completion)
{
    NSURL* request = [NSURL URLWithString:[NSString stringWithUTF8String:url.c_str()]];
    NSWindow* window = NSApp.modalWindow ?: NSApp.keyWindow ?: NSApp.mainWindow;
    if (!window || ![request.scheme isEqualToString:@"https"] || !request.host.length)
        return {};

    auto handle = std::make_shared<MacLoginSession>();
    handle->anchor.window = window;
    handle->completion = std::move(completion);
    // AppKit and the account interactor both live on the main thread. Lock
    // only there so a closed dialog or a newer attempt wins the race.
    std::weak_ptr<MacLoginSession> weak = handle;
    ASWebAuthenticationSessionCompletionHandler finish = ^(NSURL* callback, NSError* error) {
        dispatch_async(dispatch_get_main_queue(), ^{
            auto active = weak.lock();
            if (!active || !active->completion)
                return;
            auto done = std::move(active->completion);
            active->completion = {};
            active->browser = nil;
            const char* text = error ? nullptr : callback.absoluteString.UTF8String;
            done(text ? mac_login_callback(text) : std::string{});
        });
    };
    if (@available(macOS 14.4, *)) {
        auto* target = [ASWebAuthenticationSessionCallback callbackWithCustomScheme:@"prusaslicer"];
        handle->browser = [[ASWebAuthenticationSession alloc] initWithURL:request
            callback:target completionHandler:finish];
    } else {
        handle->browser = [[ASWebAuthenticationSession alloc] initWithURL:request
            callbackURLScheme:@"prusaslicer" completionHandler:finish];
    }
    handle->browser.presentationContextProvider = handle->anchor;
    if (![handle->browser start])
        return {};
    return handle;
}

} // namespace Slic3r::App::Browser
