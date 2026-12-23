#include "Language.h"
#import <Foundation/Foundation.h>

namespace lang {
static int known = -1;

juce::String hostLanguage() {
    if (const auto forced = juce::SystemStats::getEnvironmentVariable("SNAKEBITE_LANG", {}); forced.isNotEmpty())
        return forced;
    @autoreleasepool {
        NSBundle* host = [NSBundle mainBundle];
        // Some hosts run Audio Units inside an Apple helper process that says
        // nothing about the host: then the Mac's language is the best guess.
        const bool helper = [[host bundleIdentifier] hasPrefix:@"com.apple.audio"] ||
                            [[host bundlePath] containsString:@"AudioToolbox"] ||
                            [[host bundlePath] containsString:@"AUHosting"];
        NSArray<NSString*>* spoken = (helper || [[host localizations] count] == 0) ? [NSLocale preferredLanguages]
                                                                                   : [host preferredLocalizations];
        NSString* first = [spoken count] > 0 ? [spoken objectAtIndex:0] : @"en";
        return juce::String::fromUTF8([first UTF8String]);
    }
}
bool italian() {
    if (known < 0) {
        const auto l = hostLanguage().toLowerCase();
        known = l == "it" || l.startsWith("it-") || l.startsWith("it_") || l == "italian";
    }
    return known == 1;
}
void forget() {
    known = -1;
}
} // namespace lang
