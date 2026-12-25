package org.godotengine.plugin.notifications;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.os.Build;
import org.json.JSONException;
import org.json.JSONObject;

public final class NotificationReceiver extends BroadcastReceiver {
    @Override public void onReceive(Context context, Intent intent) {
        if (intent == null) return;
        String id = intent.getStringExtra("notification_id");
        if (id == null || id.isEmpty()) return;

        JSONObject data = null;
        String raw = intent.getStringExtra("notification_json");
        if (raw != null) {
            try { data = new JSONObject(raw); } catch (JSONException e) {
                android.util.Log.e("GodotNotifications", "Invalid alarm payload", e);
            }
        }
        if (data == null) data = GodotNotificationsPlugin.readItems(context).optJSONObject(id);
        if (data == null) return;

        show(context, id, data);

        String repeat = data.optString("repeat", "none").trim().toLowerCase(java.util.Locale.ROOT);
        if ("daily".equals(repeat) || "weekly".equals(repeat)) {
            long next = GodotNotificationsPlugin.nextOccurrence(data, System.currentTimeMillis());
            if (next > 0L) {
                // Persist the next occurrence as well as the original anchor.
                // This keeps get_pending() accurate and lets reboot/time-change
                // restoration reuse the exact next wall-clock occurrence.
                try {
                    data.put("timestamp", next / 1000L);
                    if (GodotNotificationsPlugin.setAlarm(context, id, data, next)) {
                        JSONObject all = GodotNotificationsPlugin.readItems(context);
                        all.put(id, data);
                        GodotNotificationsPlugin.writeItems(context, all);
                    } else {
                        android.util.Log.e("GodotNotifications", "Could not schedule next recurring alarm: " + id);
                    }
                } catch (JSONException e) {
                    android.util.Log.e("GodotNotifications", "Could not persist next recurring occurrence: " + id, e);
                }
            } else {
                android.util.Log.e("GodotNotifications", "Could not calculate next recurring occurrence: " + id);
            }
        } else {
            JSONObject all = GodotNotificationsPlugin.readItems(context);
            all.remove(id);
            GodotNotificationsPlugin.writeItems(context, all);
        }
    }

    static void show(Context context, String id, JSONObject data) {
        String channel = data.optString("channel", "godot_notifications");
        String channelName = data.optString("channel_name", "Notifications");
        NotificationManager manager = (NotificationManager) context.getSystemService(Context.NOTIFICATION_SERVICE);
        if (manager == null) return;
        if (Build.VERSION.SDK_INT >= 26) {
            manager.createNotificationChannel(new NotificationChannel(channel, channelName, NotificationManager.IMPORTANCE_DEFAULT));
        }
        Notification.Builder builder = Build.VERSION.SDK_INT >= 26
                ? new Notification.Builder(context, channel) : new Notification.Builder(context);
        builder.setContentTitle(data.optString("title", "Notification"))
                .setContentText(data.optString("body", ""))
                .setSmallIcon(17301651)
                .setAutoCancel(data.optBoolean("auto_cancel", true));
        String bigText = data.optString("big_text", "");
        if (!bigText.isEmpty()) builder.setStyle(new Notification.BigTextStyle().bigText(bigText));
        manager.notify(id.hashCode(), builder.build());
    }
}
