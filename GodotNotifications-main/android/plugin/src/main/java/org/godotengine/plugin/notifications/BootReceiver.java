package org.godotengine.plugin.notifications;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import org.json.JSONObject;
import java.util.Iterator;

/** Recreates persisted alarms after reboot, app replacement, or clock changes. */
public final class BootReceiver extends BroadcastReceiver {
    @Override public void onReceive(Context context, Intent intent) {
        if (intent == null) return;
        String action = intent.getAction();
        if (!Intent.ACTION_BOOT_COMPLETED.equals(action)
                && !Intent.ACTION_LOCKED_BOOT_COMPLETED.equals(action)
                && !Intent.ACTION_MY_PACKAGE_REPLACED.equals(action)
                && !Intent.ACTION_TIME_CHANGED.equals(action)
                && !Intent.ACTION_TIMEZONE_CHANGED.equals(action)) {
            return;
        }

        restoreSchedules(context);
    }

    private static void restoreSchedules(Context context) {
        JSONObject all = GodotNotificationsPlugin.readItems(context);
        Iterator<String> ids = all.keys();
        java.util.ArrayList<String> invalidIds = new java.util.ArrayList<>();
        long now = System.currentTimeMillis();

        while (ids.hasNext()) {
            String id = ids.next();
            JSONObject item = all.optJSONObject(id);
            if (item == null) {
                invalidIds.add(id);
                continue;
            }

            long timestampSeconds = item.optLong("timestamp", 0L);
            if (timestampSeconds <= 0L || timestampSeconds > Long.MAX_VALUE / 1000L) {
                invalidIds.add(id);
                continue;
            }

            long when = timestampSeconds * 1000L;
            String repeat = item.optString("repeat", "none").trim().toLowerCase(java.util.Locale.ROOT);

            if ("daily".equals(repeat) || "weekly".equals(repeat)) {
                // Recalculate from the original local-calendar anchor every time.
                // This handles reboot, clock changes, and time-zone changes while
                // using the device's current local calendar/time zone.
                when = GodotNotificationsPlugin.nextOccurrence(item, now);
                if (when <= now) {
                    android.util.Log.e("GodotNotifications", "Could not calculate recurring alarm restoration: " + id);
                    invalidIds.add(id);
                    continue;
                }
            } else if (when <= now) {
                // The device may have been powered off when this one-shot alarm
                // became due. Deliver it shortly after boot instead of silently
                // leaving an expired schedule behind or discarding it.
                when = now + 1000L;
            }

            if (when > now) {
                try {
                    // Persist the recalculated next timestamp so pending listings
                    // and future restores remain in sync with AlarmManager.
                    item.put("timestamp", when / 1000L);
                    if (!GodotNotificationsPlugin.setAlarm(context, id, item, when)) {
                        android.util.Log.e("GodotNotifications", "Could not restore alarm: " + id);
                    }
                } catch (org.json.JSONException e) {
                    android.util.Log.e("GodotNotifications", "Could not update restored alarm: " + id, e);
                }
            }
        }

        for (String invalidId : invalidIds) all.remove(invalidId);
        GodotNotificationsPlugin.writeItems(context, all);
    }
}
