package org.godotengine.plugin.notifications;

import android.app.AlarmManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.provider.Settings;
import android.os.Build;
import android.os.UserManager;
import org.godotengine.godot.Godot;
import org.godotengine.godot.plugin.GodotPlugin;
import org.godotengine.godot.plugin.UsedByGodot;
import org.json.JSONException;
import org.json.JSONObject;
import java.util.Calendar;
import java.util.Iterator;
import java.util.ArrayList;
import java.util.List;

public final class GodotNotificationsPlugin extends GodotPlugin {
    private static final String PREFS = "godot_notifications_schedules";
    private static final String KEY_ITEMS = "items";

    public GodotNotificationsPlugin(Godot godot) { super(godot); }

    @Override public String getPluginName() { return "GodotNotifications"; }

    private Context appContext() {
        return getActivity() == null ? null : getActivity().getApplicationContext();
    }

    /**
     * Schedule a notification using a Unix timestamp in SECONDS.
     * Optional repeat values: none, daily, weekly. Repeats preserve local wall-clock time.
     * Optional exact=true requests an exact alarm when Android allows it; otherwise it falls back.
     */
    @UsedByGodot
    public boolean scheduleNotification(String json) {
        Context context = appContext();
        if (context == null || json == null) return false;
        try {
            JSONObject item = new JSONObject(json);
            String id = item.optString("id", "").trim();
            if (id.isEmpty()) return false;

            long timestampSeconds = item.optLong("timestamp", 0L);
            if (timestampSeconds <= 0L || timestampSeconds > Long.MAX_VALUE / 1000L) return false;
            long whenMillis = timestampSeconds * 1000L;
            if (whenMillis <= System.currentTimeMillis()) return false;

            String repeat = item.optString("repeat", "none").trim().toLowerCase(java.util.Locale.ROOT);
            if (!"none".equals(repeat) && !"daily".equals(repeat) && !"weekly".equals(repeat)) {
                return false;
            }
            // Store a normalized value so receivers behave consistently even if
            // callers pass values such as "DAILY" or "Weekly".
            item.put("repeat", repeat);
            if ("daily".equals(repeat) || "weekly".equals(repeat)) {
                // Keep the first requested occurrence as the recurrence anchor.
                // timestamp is advanced after each delivery and is what callers
                // see as the next pending occurrence.
                item.put("repeat_anchor", timestampSeconds);
            } else {
                item.remove("repeat_anchor");
            }

            // Do not overwrite the persisted record unless Android accepted the alarm request.
            if (!setAlarm(context, id, item, whenMillis)) return false;
            JSONObject all = readItems(context);
            all.put(id, item);
            writeItems(context, all);
            return true;
        } catch (JSONException | SecurityException e) {
            android.util.Log.e("GodotNotifications", "Could not schedule notification", e);
            return false;
        }
    }

    @UsedByGodot
    public boolean cancelScheduledNotification(String id) {
        Context context = appContext();
        if (context == null || id == null || id.isEmpty()) return false;
        AlarmManager alarms = (AlarmManager) context.getSystemService(Context.ALARM_SERVICE);
        PendingIntent pi = pendingIntent(context, id, null);
        if (alarms != null) alarms.cancel(pi);
        pi.cancel();
        JSONObject all = readItems(context);
        all.remove(id);
        writeItems(context, all);
        return true;
    }

    @UsedByGodot
    public void cancelAllScheduledNotifications() {
        Context context = appContext();
        if (context == null) return;
        JSONObject all = readItems(context);
        Iterator<String> keys = all.keys();
        List<String> ids = new ArrayList<>();
        while (keys.hasNext()) ids.add(keys.next());
        for (String id : ids) cancelScheduledNotification(id);
    }

    @UsedByGodot
    public String getPendingNotifications() {
        Context context = appContext();
        return context == null ? "{}" : readItems(context).toString();
    }

    /** Returns whether exact alarms are currently permitted for this app. */
    @UsedByGodot
    public boolean canScheduleExactAlarms() {
        Context context = appContext();
        if (context == null) return false;
        if (Build.VERSION.SDK_INT < 31) return true;
        AlarmManager alarms = (AlarmManager) context.getSystemService(Context.ALARM_SERVICE);
        return alarms != null && alarms.canScheduleExactAlarms();
    }

    /** Opens Android's special-access screen for exact alarms (Android 12+). */
    @UsedByGodot
    public boolean requestExactAlarmPermission() {
        Context context = appContext();
        if (context == null) return false;
        if (Build.VERSION.SDK_INT < 31 || canScheduleExactAlarms()) return true;
        try {
            Intent intent = new Intent(Settings.ACTION_REQUEST_SCHEDULE_EXACT_ALARM,
                    Uri.parse("package:" + context.getPackageName()));
            intent.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            context.startActivity(intent);
            return true;
        } catch (RuntimeException e) {
            android.util.Log.e("GodotNotifications", "Could not open exact-alarm settings", e);
            return false;
        }
    }

    static boolean setAlarm(Context context, String id, JSONObject item, long whenMillis) {
        AlarmManager alarms = (AlarmManager) context.getSystemService(Context.ALARM_SERVICE);
        if (alarms == null || whenMillis <= 0L) return false;
        PendingIntent pi = pendingIntent(context, id, item);
        boolean requestExact = item != null && item.optBoolean("exact", false);
        try {
            if (Build.VERSION.SDK_INT >= 31) {
                if (requestExact && alarms.canScheduleExactAlarms()) {
                    alarms.setExactAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, whenMillis, pi);
                } else {
                    alarms.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, whenMillis, pi);
                }
            } else if (Build.VERSION.SDK_INT >= 23) {
                if (requestExact) alarms.setExactAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, whenMillis, pi);
                else alarms.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, whenMillis, pi);
            } else if (requestExact) {
                alarms.setExact(AlarmManager.RTC_WAKEUP, whenMillis, pi);
            } else {
                alarms.set(AlarmManager.RTC_WAKEUP, whenMillis, pi);
            }
            return true;
        } catch (SecurityException e) {
            android.util.Log.w("GodotNotifications", "Exact alarm permission unavailable; retrying inexact", e);
            try {
                if (Build.VERSION.SDK_INT >= 23) alarms.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, whenMillis, pi);
                else alarms.set(AlarmManager.RTC_WAKEUP, whenMillis, pi);
                return true;
            } catch (RuntimeException retryError) {
                android.util.Log.e("GodotNotifications", "Could not set fallback alarm", retryError);
                return false;
            }
        } catch (RuntimeException e) {
            android.util.Log.e("GodotNotifications", "Could not set alarm", e);
            return false;
        }
    }

    /** Compute the next local-calendar occurrence after now, preserving the original local time. */
    static long nextOccurrence(JSONObject item, long nowMillis) {
        String repeat = item.optString("repeat", "none").trim().toLowerCase(java.util.Locale.ROOT);
        long anchorSeconds = item.optLong("repeat_anchor", item.optLong("timestamp", 0L));
        if (anchorSeconds <= 0L || anchorSeconds > Long.MAX_VALUE / 1000L) return 0L;

        Calendar next = Calendar.getInstance();
        next.setTimeInMillis(anchorSeconds * 1000L);

        final int field;
        if ("daily".equals(repeat)) {
            field = Calendar.DAY_OF_YEAR;
        } else if ("weekly".equals(repeat)) {
            field = Calendar.WEEK_OF_YEAR;
        } else {
            return 0L;
        }

        // Calendar.add follows the device's local calendar and preserves the
        // wall-clock time across daylight-saving transitions, unlike adding a
        // fixed 24-hour / 7-day millisecond value.
        while (next.getTimeInMillis() <= nowMillis) {
            next.add(field, 1);
        }
        return next.getTimeInMillis();
    }

    static PendingIntent pendingIntent(Context context, String id, JSONObject item) {
        Intent intent = new Intent(context, NotificationReceiver.class);
        intent.setAction("org.godotengine.plugin.notifications.SHOW." + id);
        intent.putExtra("notification_id", id);
        if (item != null) intent.putExtra("notification_json", item.toString());
        int flags = PendingIntent.FLAG_UPDATE_CURRENT;
        if (Build.VERSION.SDK_INT >= 23) flags |= PendingIntent.FLAG_IMMUTABLE;
        return PendingIntent.getBroadcast(context, id.hashCode(), intent, flags);
    }

    /**
     * Keep schedules in device-protected storage so the boot receiver can read
     * them before the first unlock after a restart (Android 7.0+).
     * Existing credential-protected schedules are migrated when possible.
     */
    static Context storageContext(Context context) {
        if (Build.VERSION.SDK_INT < 24) return context;
        Context deviceContext = context.createDeviceProtectedStorageContext();
        try {
            String deviceItems = deviceContext.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
                    .getString(KEY_ITEMS, null);
            UserManager userManager = (UserManager) context.getSystemService(Context.USER_SERVICE);
            // Credential-protected preferences cannot be accessed before unlock.
            if (userManager != null && userManager.isUserUnlocked()) {
                String credentialItems = context.getSharedPreferences(PREFS, Context.MODE_PRIVATE)
                        .getString(KEY_ITEMS, null);
                if ((deviceItems == null || "{}".equals(deviceItems))
                        && credentialItems != null && !"{}".equals(credentialItems)) {
                    deviceContext.moveSharedPreferencesFrom(context, PREFS);
                }
            }
        } catch (RuntimeException e) {
            android.util.Log.w("GodotNotifications", "Could not migrate schedule storage", e);
        }
        return deviceContext;
    }

    static JSONObject readItems(Context context) {
        Context store = storageContext(context);
        String raw = store.getSharedPreferences(PREFS, Context.MODE_PRIVATE).getString(KEY_ITEMS, "{}");
        try { return new JSONObject(raw); } catch (JSONException e) {
            android.util.Log.e("GodotNotifications", "Corrupt schedule store; starting empty", e);
            return new JSONObject();
        }
    }

    static void writeItems(Context context, JSONObject items) {
        Context store = storageContext(context);
        store.getSharedPreferences(PREFS, Context.MODE_PRIVATE).edit().putString(KEY_ITEMS, items.toString()).commit();
    }
}
