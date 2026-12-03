package berlin.yuna.podlord;

import android.content.Intent;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.pm.PackageManager;
import android.content.res.Configuration;
import android.os.Build;
import android.os.Bundle;
import android.provider.Settings;
import android.view.KeyEvent;
import java.security.SecureRandom;
import java.util.concurrent.atomic.AtomicInteger;
import java.util.concurrent.atomic.AtomicReference;
import org.qtproject.qt.android.bindings.QtActivity;

/** Qt activity for native input and lifecycle-bound Android authorization. */
public final class PodlordActivity extends QtActivity {
    private final GkeAuthorization gkeAuthorization = new GkeAuthorization(this);
    private static final String ERROR_CHANNEL = "cluster-errors";
    private static final int NOTIFICATION_PERMISSION_REQUEST = 8042;
    private static final AtomicInteger notificationId = new AtomicInteger(new SecureRandom().nextInt(1000000000));
    private static final AtomicReference<String[]> pendingNotificationTarget = new AtomicReference<>();

    private static native void notifyNotificationPermission(int status);
    private static native void notifyNotificationActivated(String session, String contextId, String path);

    @Override
    public void onCreate(final Bundle state) {
        super.onCreate(state);
        acceptNotificationIntent(getIntent());
    }

    @Override
    protected void onNewIntent(final Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        acceptNotificationIntent(intent);
    }

    private void acceptNotificationIntent(final Intent intent) {
        if (intent == null) return;
        final String session = intent.getStringExtra("notificationSession");
        final String contextId = intent.getStringExtra("notificationContextId");
        final String path = intent.getStringExtra("notificationPath");
        if (session == null || contextId == null || path == null) return;
        pendingNotificationTarget.set(new String[]{session, contextId, path});
        intent.removeExtra("notificationSession");
        intent.removeExtra("notificationContextId");
        intent.removeExtra("notificationPath");
        try {
            notifyNotificationActivated(session, contextId, path);
            pendingNotificationTarget.set(null);
        } catch (final UnsatisfiedLinkError notStarted) {
            // The native callback consumes this target after Qt starts.
        }
    }

    public static String[] takePendingNotificationTarget() {
        return pendingNotificationTarget.getAndSet(null);
    }

    public static int notificationPermissionStatus(final Context context) {
        final NotificationManager manager = (NotificationManager) context.getSystemService(Context.NOTIFICATION_SERVICE);
        if (manager == null) return 3;
        if (!manager.areNotificationsEnabled()) {
            if (Build.VERSION.SDK_INT >= 33 && context.checkSelfPermission("android.permission.POST_NOTIFICATIONS") != PackageManager.PERMISSION_GRANTED)
                return 0;
            return 2;
        }
        if (Build.VERSION.SDK_INT >= 26) {
            final NotificationChannel channel = manager.getNotificationChannel(ERROR_CHANNEL);
            if (channel != null && channel.getImportance() == NotificationManager.IMPORTANCE_NONE) return 2;
        }
        return 1;
    }

    public void requestNotificationPermission() {
        if (Build.VERSION.SDK_INT >= 33 && checkSelfPermission("android.permission.POST_NOTIFICATIONS") != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[]{"android.permission.POST_NOTIFICATIONS"}, NOTIFICATION_PERMISSION_REQUEST);
            return;
        }
        notifyNotificationPermission(notificationPermissionStatus(this));
    }

    @Override
    public void onRequestPermissionsResult(final int requestCode, final String[] permissions, final int[] results) {
        super.onRequestPermissionsResult(requestCode, permissions, results);
        if (requestCode == NOTIFICATION_PERMISSION_REQUEST)
            notifyNotificationPermission(results.length > 0 && results[0] == PackageManager.PERMISSION_GRANTED
                ? notificationPermissionStatus(this) : 2);
    }

    public void openNotificationSettings() {
        final Intent intent = new Intent(Build.VERSION.SDK_INT >= 26
            ? Settings.ACTION_APP_NOTIFICATION_SETTINGS : Settings.ACTION_APPLICATION_DETAILS_SETTINGS);
        if (Build.VERSION.SDK_INT >= 26) intent.putExtra(Settings.EXTRA_APP_PACKAGE, getPackageName());
        else intent.setData(android.net.Uri.parse("package:" + getPackageName()));
        startActivity(intent);
    }

    public static void showProblemNotification(final Context context, final String title, final String body,
                                               final String session, final String contextId, final String path) {
        if (notificationPermissionStatus(context) != 1) return;
        final NotificationManager manager = (NotificationManager) context.getSystemService(Context.NOTIFICATION_SERVICE);
        if (manager == null) return;
        if (Build.VERSION.SDK_INT >= 26) manager.createNotificationChannel(new NotificationChannel(
            ERROR_CHANNEL, "Cluster errors", NotificationManager.IMPORTANCE_DEFAULT));
        final int id = notificationId.incrementAndGet();
        final Intent open = new Intent(context, PodlordActivity.class);
        open.putExtra("notificationSession", session);
        open.putExtra("notificationContextId", contextId);
        open.putExtra("notificationPath", path);
        open.addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_CLEAR_TOP);
        final PendingIntent click = PendingIntent.getActivity(context, id, open,
            PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
        final Notification.Builder builder = Build.VERSION.SDK_INT >= 26
            ? new Notification.Builder(context, ERROR_CHANNEL) : new Notification.Builder(context);
        manager.notify(id, builder.setSmallIcon(R.drawable.podlord_icon).setContentTitle(title)
            .setContentText(body).setAutoCancel(true).setContentIntent(click).build());
    }

    /**
     * Routes Home and End through Qt before the platform input editor consumes them.
     * @param event original Android event, including modifiers and repeat state
     * @return whether Qt or the normal Android dispatcher handled the event
     */
    @Override
    public boolean dispatchKeyEvent(final KeyEvent event) {
        final int key = event.getKeyCode();
        if (key == KeyEvent.KEYCODE_MOVE_HOME || key == KeyEvent.KEYCODE_MOVE_END) {
            if (event.getAction() == KeyEvent.ACTION_DOWN && super.onKeyDown(key, event)) return true;
            if (event.getAction() == KeyEvent.ACTION_UP && super.onKeyUp(key, event)) return true;
        }
        return super.dispatchKeyEvent(event);
    }

    private static native void notifyTypographyChanged();

    @Override
    public void onConfigurationChanged(final Configuration configuration) {
        super.onConfigurationChanged(configuration);
        try {
            notifyTypographyChanged();
        } catch (final UnsatisfiedLinkError notStarted) {
            // Qt reads the current configuration when its native library starts.
        }
    }

    /** Starts one user-confirmed GKE authorization attempt. */
    public boolean startGkeAuthorization(final long requestId) {
        return gkeAuthorization.start(requestId);
    }

    /** Cancels the matching GKE authorization attempt without completing another attempt. */
    public boolean cancelGkeAuthorization(final long requestId) {
        return gkeAuthorization.cancel(requestId);
    }

    @Override
    protected void onActivityResult(final int requestCode, final int resultCode, final Intent data) {
        if (!gkeAuthorization.activityResult(requestCode, resultCode, data)) {
            super.onActivityResult(requestCode, resultCode, data);
        }
    }

    @Override
    protected void onDestroy() {
        gkeAuthorization.activityDestroyed();
        super.onDestroy();
    }
}
