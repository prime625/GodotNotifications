package org.godotengine.plugin.notifications;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import org.json.JSONObject;
import java.util.Iterator;

public final class BootReceiver extends BroadcastReceiver {
    @Override public void onReceive(Context context, Intent intent) {
        if (intent == null) return;
        String action = intent.getAction();
        if (!Intent.ACTION_BOOT_COMPLETED.equals(action) && !Intent.ACTION_MY_PACKAGE_REPLACED.equals(action)) return;

        JSONObject all = GodotNotificationsPlugin.readItems(context);
        Iterator<String> ids = all.keys();
        java.util.ArrayList<String> invalidIds = new java.util.ArrayList<>();
        long now = System.currentTimeMillis();
        while (ids.hasNext()) {
            String id = ids.next();
            JSONObject item = all.optJSONObject(id);
            if (item == null) continue;
            long timestampSeconds = item.optLong("timestamp", 0L);
            if (timestampSeconds <= 0L || timestampSeconds > Long.MAX_VALUE / 1000L) {
                invalidIds.add(id);
                continue;
            }
            long when = timestampSeconds * 1000L;
            String repeat = item.optString("repeat", "none");
            if (when <= now) {
                if ("daily".equals(repeat) || "weekly".equals(repeat)) {
                    when = GodotNotificationsPlugin.nextOccurrence(item, now);
                } else {
                    invalidIds.add(id);
                    continue;
                }
            }
            if (when > now && !GodotNotificationsPlugin.setAlarm(context, id, item, when)) {
                android.util.Log.e("GodotNotifications", "Could not restore alarm after reboot: " + id);
            }
        }
        for (String invalidId : invalidIds) all.remove(invalidId);
        GodotNotificationsPlugin.writeItems(context, all);
    }
}
