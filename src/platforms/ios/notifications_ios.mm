#import <Foundation/Foundation.h>
#import <UserNotifications/UserNotifications.h>
#import <dispatch/dispatch.h>

#include "notifications_ios.h"

#include <godot_cpp/variant/json.hpp>
#include <godot_cpp/variant/utility_functions.hpp>

@interface GodotNotificationsCenterDelegate : NSObject <UNUserNotificationCenterDelegate>
@end

@implementation GodotNotificationsCenterDelegate

- (void)userNotificationCenter:(UNUserNotificationCenter *)center
       willPresentNotification:(UNNotification *)notification
         withCompletionHandler:(void (^)(UNNotificationPresentationOptions options))completionHandler {
    (void)center;
    (void)notification;
    completionHandler(UNNotificationPresentationOptionAlert |
            UNNotificationPresentationOptionSound |
            UNNotificationPresentationOptionBadge);
}

- (void)userNotificationCenter:(UNUserNotificationCenter *)center
 didReceiveNotificationResponse:(UNNotificationResponse *)response
          withCompletionHandler:(void (^)(void))completionHandler {
    (void)center;
    UNNotificationRequest *request = response.notification.request;
    NSDictionary *userInfo = request.content.userInfo;
    NSString *identifier = userInfo[@"godot_notifications_id"];
    if (identifier == nil || identifier.length == 0) {
        identifier = request.identifier;
    }

    NSString *action = response.actionIdentifier;
    if ([action isEqualToString:UNNotificationDefaultActionIdentifier]) {
        action = @"open";
    }

    NSMutableDictionary *payload = [NSMutableDictionary dictionary];
    payload[@"id"] = identifier != nil ? identifier : @"";
    payload[@"action"] = action != nil ? action : @"open";
    payload[@"title"] = request.content.title != nil ? request.content.title : @"";
    payload[@"body"] = request.content.body != nil ? request.content.body : @"";

    NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
    [defaults setObject:payload forKey:@"GodotNotifications.LastAction"];
    [defaults synchronize];
    completionHandler();
}

@end

namespace godot {
namespace {

static GodotNotificationsCenterDelegate *s_notification_delegate = nil;

static void install_notification_delegate_if_available() {
    UNUserNotificationCenter *center = [UNUserNotificationCenter currentNotificationCenter];
    if (center.delegate == nil) {
        s_notification_delegate = [[GodotNotificationsCenterDelegate alloc] init];
        center.delegate = s_notification_delegate;
    }
}

static NSString *to_ns_string(const String &p_value) {
    CharString utf8 = p_value.utf8();
    return [NSString stringWithUTF8String:utf8.get_data()];
}

static String from_ns_string(NSString *p_value) {
    if (p_value == nil) {
        return String();
    }
    NSData *data = [p_value dataUsingEncoding:NSUTF8StringEncoding];
    if (data == nil) {
        return String();
    }
    return String::utf8(static_cast<const char *>(data.bytes), static_cast<int>(data.length));
}

static NSDictionary *load_saved_schedules() {
    NSDictionary *saved = [[NSUserDefaults standardUserDefaults] dictionaryForKey:@"GodotNotifications.Pending"];
    return saved != nil ? saved : @{};
}

static void save_schedule(const String &p_id, const Dictionary &p_notification) {
    NSString *identifier = to_ns_string(p_id);
    NSString *json = to_ns_string(JSON::stringify(p_notification));
    NSMutableDictionary *saved = [NSMutableDictionary dictionaryWithDictionary:load_saved_schedules()];
    saved[identifier] = json;
    NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
    [defaults setObject:saved forKey:@"GodotNotifications.Pending"];
    [defaults synchronize];
}

static void erase_saved_schedule(const String &p_id) {
    NSString *identifier = to_ns_string(p_id);
    NSMutableDictionary *saved = [NSMutableDictionary dictionaryWithDictionary:load_saved_schedules()];
    [saved removeObjectForKey:identifier];
    NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
    [defaults setObject:saved forKey:@"GodotNotifications.Pending"];
    [defaults synchronize];
}

static UNMutableNotificationContent *make_content(const Dictionary &p_notification) {
    UNMutableNotificationContent *content = [[UNMutableNotificationContent alloc] init];

    String title = String(p_notification.get("title", "Notification"));
    String body = String(p_notification.get("body", ""));
    String subtitle = String(p_notification.get("subtext", p_notification.get("summary_text", "")));
    String thread = String(p_notification.get("channel", "general"));
    String category = String(p_notification.get("category", ""));
    bool sound = bool(p_notification.get("sound", true));

    content.title = to_ns_string(title);
    content.body = to_ns_string(body);
    if (!subtitle.is_empty()) {
        content.subtitle = to_ns_string(subtitle);
    }
    if (!thread.is_empty()) {
        // iOS uses thread identifiers to visually group related notifications.
        content.threadIdentifier = to_ns_string(thread);
    }
    if (!category.is_empty()) {
        content.categoryIdentifier = to_ns_string(category);
    }
    if (sound) {
        content.sound = [UNNotificationSound defaultSound];
    }

    String identifier = String(p_notification.get("id", ""));
    if (!identifier.is_empty()) {
        content.userInfo = @{@"godot_notifications_id": to_ns_string(identifier)};
    }

    return content;
}

static bool submit_request(UNNotificationRequest *p_request) {
    if (p_request == nil) {
        return false;
    }

    // UNUserNotificationCenter is asynchronous. The public GDExtension API
    // reports whether the request was accepted for submission, not whether
    // iOS has displayed it yet.
    [[UNUserNotificationCenter currentNotificationCenter]
        addNotificationRequest:p_request
        withCompletionHandler:^(NSError *error) {
            if (error != nil) {
                NSLog(@"GodotNotifications: iOS notification request failed: %@", error.localizedDescription);
            }
        }];
    return true;
}

static bool make_scheduled_trigger(const Dictionary &p_notification, UNNotificationTrigger **r_trigger) {
    if (r_trigger == nullptr) {
        return false;
    }
    *r_trigger = nil;

    int64_t timestamp = int64_t(p_notification.get("timestamp", int64_t(0)));
    if (timestamp <= 0) {
        return false;
    }

    NSDate *date = [NSDate dateWithTimeIntervalSince1970:static_cast<NSTimeInterval>(timestamp)];
    if ([date timeIntervalSinceNow] <= 0.0) {
        return false;
    }

    String repeat_value = String(p_notification.get("repeat", "none")).to_lower();
    NSString *repeat = to_ns_string(repeat_value);
    NSCalendar *calendar = [NSCalendar currentCalendar];
    NSDateComponents *full = [calendar components:(NSCalendarUnitEra |
            NSCalendarUnitYear |
            NSCalendarUnitMonth |
            NSCalendarUnitDay |
            NSCalendarUnitHour |
            NSCalendarUnitMinute |
            NSCalendarUnitSecond |
            NSCalendarUnitWeekday) fromDate:date];

    if ([repeat isEqualToString:@"none"] || repeat.length == 0) {
        NSDateComponents *components = [[NSDateComponents alloc] init];
        components.era = full.era;
        components.year = full.year;
        components.month = full.month;
        components.day = full.day;
        components.hour = full.hour;
        components.minute = full.minute;
        components.second = full.second;
        *r_trigger = [UNCalendarNotificationTrigger triggerWithDateMatchingComponents:components repeats:NO];
        return *r_trigger != nil;
    }

    NSDateComponents *components = [[NSDateComponents alloc] init];
    components.hour = full.hour;
    components.minute = full.minute;
    components.second = full.second;

    if ([repeat isEqualToString:@"daily"]) {
        *r_trigger = [UNCalendarNotificationTrigger triggerWithDateMatchingComponents:components repeats:YES];
        return *r_trigger != nil;
    }

    if ([repeat isEqualToString:@"weekly"]) {
        components.weekday = full.weekday;
        *r_trigger = [UNCalendarNotificationTrigger triggerWithDateMatchingComponents:components repeats:YES];
        return *r_trigger != nil;
    }

    return false;
}

} // namespace

bool ios_notifications_is_available() {
    @autoreleasepool {
        return [UNUserNotificationCenter class] != nil;
    }
}

void ios_notifications_request_permission(const Callable &p_callback) {
    @autoreleasepool {
        install_notification_delegate_if_available();
        UNUserNotificationCenter *center = [UNUserNotificationCenter currentNotificationCenter];
        Callable callback = p_callback;

        [center requestAuthorizationWithOptions:(UNAuthorizationOptionAlert |
                UNAuthorizationOptionSound |
                UNAuthorizationOptionBadge)
            completionHandler:^(BOOL granted, NSError *error) {
                (void)error;
                dispatch_async(dispatch_get_main_queue(), ^{
                    @autoreleasepool {
                        Array arguments;
                        arguments.append(static_cast<bool>(granted));
                        callback.callv(arguments);
                    }
                });
            }];
    }
}

bool ios_notifications_send(const Dictionary &p_notification) {
    @autoreleasepool {
        install_notification_delegate_if_available();
        String identifier = String(p_notification.get("id", "notification"));
        if (identifier.is_empty()) {
            UtilityFunctions::push_warning("GodotNotifications: iOS send() requires a non-empty notification id.");
            return false;
        }

        NSString *native_identifier = to_ns_string(identifier);
        UNUserNotificationCenter *center = [UNUserNotificationCenter currentNotificationCenter];
        [center removeDeliveredNotificationsWithIdentifiers:@[native_identifier]];
        UNMutableNotificationContent *content = make_content(p_notification);
        UNNotificationRequest *request = [UNNotificationRequest
            requestWithIdentifier:native_identifier
            content:content
            trigger:nil];

        return submit_request(request);
    }
}

bool ios_notifications_schedule(const Dictionary &p_notification) {
    @autoreleasepool {
        install_notification_delegate_if_available();
        String identifier = String(p_notification.get("id", ""));
        if (identifier.is_empty()) {
            UtilityFunctions::push_warning("GodotNotifications: iOS schedule() requires a non-empty notification id.");
            return false;
        }

        UNNotificationTrigger *trigger = nil;
        if (!make_scheduled_trigger(p_notification, &trigger)) {
            UtilityFunctions::push_warning("GodotNotifications: iOS schedule() requires a future Unix timestamp and repeat='none', 'daily', or 'weekly'.");
            return false;
        }

        UNMutableNotificationContent *content = make_content(p_notification);
        UNNotificationRequest *request = [UNNotificationRequest
            requestWithIdentifier:to_ns_string(identifier)
            content:content
            trigger:trigger];

        if (!submit_request(request)) {
            return false;
        }

        save_schedule(identifier, p_notification);
        return true;
    }
}

Dictionary ios_notifications_consume_action() {
    @autoreleasepool {
        Dictionary result;
        NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
        NSDictionary *payload = [defaults dictionaryForKey:@"GodotNotifications.LastAction"];
        if (payload == nil) {
            return result;
        }

        for (id key in payload) {
            id value = payload[key];
            if ([key isKindOfClass:[NSString class]] && [value isKindOfClass:[NSString class]]) {
                result[from_ns_string((NSString *)key)] = from_ns_string((NSString *)value);
            }
        }

        [defaults removeObjectForKey:@"GodotNotifications.LastAction"];
        [defaults synchronize];
        return result;
    }
}

bool ios_notifications_cancel(const String &p_id) {
    @autoreleasepool {
        if (p_id.is_empty()) {
            return false;
        }

        NSString *identifier = to_ns_string(p_id);
        UNUserNotificationCenter *center = [UNUserNotificationCenter currentNotificationCenter];
        [center removePendingNotificationRequestsWithIdentifiers:@[identifier]];
        [center removeDeliveredNotificationsWithIdentifiers:@[identifier]];
        erase_saved_schedule(p_id);
        return true;
    }
}

void ios_notifications_cancel_all() {
    @autoreleasepool {
        UNUserNotificationCenter *center = [UNUserNotificationCenter currentNotificationCenter];
        [center removeAllPendingNotificationRequests];
        [center removeAllDeliveredNotifications];
        NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
        [defaults removeObjectForKey:@"GodotNotifications.Pending"];
        [defaults removeObjectForKey:@"GodotNotifications.LastAction"];
        [defaults synchronize];
    }
}

Array ios_notifications_get_pending() {
    @autoreleasepool {
        Array result;
        NSDictionary *saved = load_saved_schedules();
        NSArray *keys = [[saved allKeys] sortedArrayUsingSelector:@selector(compare:)];
        int64_t now = static_cast<int64_t>([[NSDate date] timeIntervalSince1970]);

        for (NSString *key in keys) {
            id raw = saved[key];
            if (![raw isKindOfClass:[NSString class]]) {
                continue;
            }

            Variant parsed = JSON::parse_string(from_ns_string((NSString *)raw));
            if (parsed.get_type() != Variant::DICTIONARY) {
                continue;
            }

            Dictionary item = parsed;
            String repeat = String(item.get("repeat", "none")).to_lower();
            int64_t timestamp = int64_t(item.get("timestamp", int64_t(0)));
            if (repeat != "daily" && repeat != "weekly" && timestamp <= now) {
                continue;
            }

            item["id"] = from_ns_string(key);
            result.append(item);
        }

        return result;
    }
}

} // namespace godot
