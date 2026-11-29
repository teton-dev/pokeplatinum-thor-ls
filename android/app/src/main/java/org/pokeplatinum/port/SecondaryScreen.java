package org.pokeplatinum.port;

import android.app.Activity;
import android.app.Presentation;
import android.content.Context;
import android.hardware.display.DisplayManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;
import android.view.Display;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewGroup;
import android.view.Window;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;

/**
 * Puts the DS bottom screen on a second physical display (the AYN Thor's lower panel,
 * or any other dual-screen device / external display).
 *
 * The Presentation hosts a SurfaceView whose Surface is handed to libntr, which renders
 * the bottom screen into it with the game's own GL context (sim_display.cpp). Touches on
 * the SurfaceView become DS touch screen input.
 */
final class SecondaryScreen implements DisplayManager.DisplayListener {
    private static final String TAG = "SecondaryScreen";

    private final Activity activity;
    private final DisplayManager displayManager;
    private ScreenPresentation presentation;
    private boolean wanted;

    SecondaryScreen(Activity activity) {
        this.activity = activity;
        this.displayManager = (DisplayManager) activity.getSystemService(Context.DISPLAY_SERVICE);
        displayManager.registerDisplayListener(this, new Handler(Looper.getMainLooper()));
    }

    /**
     * Puts a view (the settings) over the bottom screen, so that the top screen stays visible while it is used
     * (a colour change shows at once). False when there is no second display.
     */
    boolean hostOverlay(View view) {
        return presentation != null && presentation.hostOverlay(view);
    }

    void show() {
        wanted = true;
        update();
    }

    void hide() {
        wanted = false;
        dismiss();
    }

    void release() {
        hide();
        displayManager.unregisterDisplayListener(this);
    }

    /**
     * The pacing watchdog's remedies (native, when every swap waits a refresh after fast-forward): 0 the lower screen's
     * window draws a frame, as when the settings open over it, which ended the stall; 1 its surface is made again.
     */
    void unstick(int step) {
        log("unstick " + step + (presentation != null ? "" : " (no bottom screen)"));
        if (presentation != null) {
            presentation.unstick(step);
        }
    }

    /** Places the lower screen again: the game's window moved to another display (see PlatinumActivity). */
    void refresh() {
        if (wanted && presentation == null) {
            log("refresh: no bottom screen yet, the game is on display " + ownDisplayId() + "; " + describeDisplays());
        }
        if (wanted) {
            update();
        }
    }

    private int ownDisplayId() {
        // The window's display first: right after a move to another display the activity's can still be the old one
        Display windowDisplay = activity.getWindow().getDecorView().getDisplay();
        if (windowDisplay != null) {
            return windowDisplay.getDisplayId();
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R && activity.getDisplay() != null) {
            return activity.getDisplay().getDisplayId();
        }
        //noinspection deprecation
        return activity.getWindowManager().getDefaultDisplay().getDisplayId();
    }

    /** Every display, for the log: id, state, flags, and which one the game's window is on. */
    private String describeDisplays() {
        StringBuilder text = new StringBuilder("displays");
        for (Display display : displayManager.getDisplays()) {
            text.append(' ').append(display.getDisplayId()).append(":state ").append(display.getState())
                    .append(display.isValid() ? "" : " invalid")
                    .append(" flags 0x").append(Integer.toHexString(display.getFlags()));
        }
        return text.toString();
    }

    private Display pickDisplay() {
        return lowerDisplay(displayManager, ownDisplayId());
    }

    /**
     * The display for the lower screen: a physical panel other than ownId's and the main one, or null on a one-screen
     * device. Also used by SinjohDS's launcher for its game list.
     */
    static Display lowerDisplay(DisplayManager displayManager, int ownId) {
        // The lowest id: a built-in panel's, since a display added later, such as a TV being cast to, gets a higher one.
        // Not getDisplays(DISPLAY_CATEGORY_PRESENTATION): that lists wireless, HDMI and virtual displays before built-in
        // ones, so casting moved the lower screen to the TV, which then no longer mirrored the top screen
        Display lowest = null;
        for (Display display : displayManager.getDisplays()) {
            int id = display.getDisplayId();
            if (id == ownId || id == Display.DEFAULT_DISPLAY) {
                continue;
            }
            if (!display.isValid() || (display.getFlags() & Display.FLAG_PRIVATE) != 0) {
                continue; // gone, or someone else's virtual display (screen recorders, casting apps)
            }
            if (lowest == null || id < lowest.getDisplayId()) {
                lowest = display;
            }
        }
        // This one or none: while a handheld's panel is off (as it can be at app start), a TV must not stand in
        return lowest != null && lowest.getState() != Display.STATE_OFF ? lowest : null;
    }

    private void update() {
        if (!wanted || activity.isFinishing() || activity.isDestroyed()) {
            dismiss();
            return;
        }

        Display target = pickDisplay();
        if (presentation != null && target != null
                && presentation.getDisplay().getDisplayId() == target.getDisplayId()) {
            return; // already there
        }

        dismiss();
        if (target == null) {
            log("No display for the bottom screen (the game is on display " + ownDisplayId() + "; " + describeDisplays() + ")");
            return; // single screen: the game falls back to its normal layout
        }

        try {
            presentation = new ScreenPresentation(activity, target);
            presentation.show();
            log("Bottom screen on display " + target.getDisplayId() + " (" + target.getName() + ")");
            if (activity instanceof PlatinumActivity) {
                ((PlatinumActivity) activity).settingsRehome();
            }
        } catch (WindowManager.InvalidDisplayException | WindowManager.BadTokenException e) {
            // The display went away while we were choosing it; the listener will retry
            log("Could not show the bottom screen: " + e);
            presentation = null;
        }
    }

    private void dismiss() {
        ScreenPresentation closing = presentation;
        if (closing != null) {
            // Cleared first: otherwise settingsOrphaned puts the settings back into the window being closed
            presentation = null;
            closing.releaseOverlay();
            if (activity instanceof PlatinumActivity) {
                ((PlatinumActivity) activity).settingsOrphaned();
            }
            try {
                closing.dismiss();
            } catch (RuntimeException ignored) {
                // already gone with its display
            }
        }
    }

    @Override
    public void onDisplayAdded(int displayId) {
        log("display " + displayId + " added");
        update();
    }

    @Override
    public void onDisplayRemoved(int displayId) {
        log("display " + displayId + " removed");
        update();
    }

    @Override
    public void onDisplayChanged(int displayId) {
        update();
    }

    // Implemented in libntr (sim_display.cpp)
    static native void nativeSurfaceChanged(Surface surface);
    static native void nativeSurfaceDestroyed();
    static native void nativeTouch(boolean down, float x, float y);
    static native void nativeLog(String text);

    /**
     * To logcat and to the data directory's app-log.txt (libntr's SIM_Android_Log): some devices keep only error
     * lines in logcat (the Retroid Pocket Duo).
     */
    static void log(String text) {
        Log.i(TAG, text);
        try {
            nativeLog(text);
        } catch (UnsatisfiedLinkError ignored) {
            // the native library isn't loaded yet
        }
    }

    /**
     * A window over its whole panel, without the system bars (a swipe shows them for a while): the game's on the top
     * screen, the lower screen's, the SinjohDS picker's. Hiding the bars alone isn't enough: the window still left
     * their space out (the Retroid Pocket Duo's 1280x960 lower panel gave the game 1280x912, so the 4:3 picture shrank,
     * with black bars at its sides and a white band below; the Thor's top screen gave SDL 1920x970 of 1920x1080).
     * Called again whenever the bars may have come back (focus changes, resume).
     */
    static void fillDisplay(Window window) {
        if (window == null) {
            return;
        }
        // Makes the window's decor if it has none yet (an activity's onCreate before setContentView): the insets
        // controller below needs it (SinjohDS 5 crashed in the picker's onCreate without this)
        window.getDecorView();
        window.setBackgroundDrawable(new android.graphics.drawable.ColorDrawable(android.graphics.Color.BLACK));
        WindowManager.LayoutParams params = window.getAttributes();
        params.layoutInDisplayCutoutMode = Build.VERSION.SDK_INT >= Build.VERSION_CODES.R
                ? WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_ALWAYS
                : WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        window.setAttributes(params);
        window.addFlags(WindowManager.LayoutParams.FLAG_FULLSCREEN);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            window.setDecorFitsSystemWindows(false);
        } else {
            window.addFlags(WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS);
        }
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
            WindowInsetsController controller = window.getInsetsController();
            if (controller != null) {
                controller.hide(WindowInsets.Type.systemBars());
                controller.setSystemBarsBehavior(
                        WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
            }
        } else {
            //noinspection deprecation
            window.getDecorView().setSystemUiVisibility(
                    View.SYSTEM_UI_FLAG_FULLSCREEN
                            | View.SYSTEM_UI_FLAG_HIDE_NAVIGATION
                            | View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY
                            | View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
                            | View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION
                            | View.SYSTEM_UI_FLAG_LAYOUT_STABLE);
        }
    }

    private static final class ScreenPresentation extends Presentation {
        private SurfaceView surfaceView;
        private int touchPointerId = -1;
        private android.widget.FrameLayout frame;
        private View overlay;

        ScreenPresentation(Context context, Display display) {
            super(context, display);
        }

        boolean hostOverlay(View view) {
            if (frame == null) {
                return false;
            }
            releaseOverlay();
            if (view.getParent() instanceof ViewGroup) {
                ((ViewGroup) view.getParent()).removeView(view);
            }
            frame.addView(view, new android.widget.FrameLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
            overlay = view;
            return true;
        }

        void unstick(int step) {
            if (frame == null) {
                return;
            }
            if (step == 0 || surfaceView == null) {
                View blank = new View(getContext());
                frame.addView(blank, new android.widget.FrameLayout.LayoutParams(1, 1));
                frame.postDelayed(() -> frame.removeView(blank), 250);
            } else {
                frame.removeView(surfaceView);
                frame.addView(surfaceView, 0, new android.widget.FrameLayout.LayoutParams(
                        ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
            }
        }

        void releaseOverlay() {
            if (overlay != null && frame != null) {
                frame.removeView(overlay);
            }
            overlay = null;
        }

        @Override
        protected void onCreate(Bundle savedInstanceState) {
            super.onCreate(savedInstanceState);

            Window window = getWindow();
            if (window != null) {
                // Not focusable: touching the lower panel must not pull keyboard/gamepad
                // focus away from the game activity on the top panel.
                window.addFlags(WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                        | WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL
                        | WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            }

            // The panel's fastest mode of its size: the game waits on this display's vsync once a frame (the
            // top screen's too), so at 60 Hz the two waits made 30 frames a second
            Display shown = getDisplay();
            if (window != null && shown != null) {
                Display.Mode current = shown.getMode();
                Display.Mode best = current;
                for (Display.Mode mode : shown.getSupportedModes()) {
                    if (mode.getPhysicalWidth() == current.getPhysicalWidth()
                            && mode.getPhysicalHeight() == current.getPhysicalHeight()
                            && mode.getRefreshRate() > best.getRefreshRate()) {
                        best = mode;
                    }
                }
                WindowManager.LayoutParams params = window.getAttributes();
                params.preferredDisplayModeId = best.getModeId();
                window.setAttributes(params);
            }

            surfaceView = new SurfaceView(getContext());
            surfaceView.getHolder().addCallback(new SurfaceHolder.Callback() {
                @Override
                public void surfaceCreated(SurfaceHolder holder) {
                }

                @Override
                public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
                    log("surface changed " + width + "x" + height);
                    nativeSurfaceChanged(holder.getSurface());
                }

                @Override
                public void surfaceDestroyed(SurfaceHolder holder) {
                    log("surface destroyed");
                    // Returns once the renderer has let go of the surface
                    nativeSurfaceDestroyed();
                }
            });
            surfaceView.setOnTouchListener(this::onTouch);
            frame = new android.widget.FrameLayout(getContext());
            frame.addView(surfaceView, new android.widget.FrameLayout.LayoutParams(
                    ViewGroup.LayoutParams.MATCH_PARENT, ViewGroup.LayoutParams.MATCH_PARENT));
            setContentView(frame);
            SecondaryScreen.fillDisplay(getWindow());
        }

        @Override
        public void onWindowFocusChanged(boolean hasFocus) {
            super.onWindowFocusChanged(hasFocus);
            SecondaryScreen.fillDisplay(getWindow());
        }

        // The DS has one stylus: follow the first finger down until it lifts
        private boolean onTouch(View view, MotionEvent event) {
            int action = event.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN) {
                // Deliver moves as they happen instead of batching them per frame
                view.requestUnbufferedDispatch(event);
            }

            int index = event.getActionIndex();
            switch (action) {
                case MotionEvent.ACTION_DOWN:
                case MotionEvent.ACTION_POINTER_DOWN:
                    if (touchPointerId == -1) {
                        touchPointerId = event.getPointerId(index);
                        nativeTouch(true, event.getX(index), event.getY(index));
                    }
                    break;
                case MotionEvent.ACTION_MOVE: {
                    int pointerIndex = event.findPointerIndex(touchPointerId);
                    if (pointerIndex != -1) {
                        nativeTouch(true, event.getX(pointerIndex), event.getY(pointerIndex));
                    }
                    break;
                }
                case MotionEvent.ACTION_UP:
                case MotionEvent.ACTION_POINTER_UP:
                    if (event.getPointerId(index) == touchPointerId) {
                        nativeTouch(false, event.getX(index), event.getY(index));
                        touchPointerId = -1;
                    }
                    break;
                case MotionEvent.ACTION_CANCEL:
                    nativeTouch(false, 0, 0);
                    touchPointerId = -1;
                    break;
                default:
                    break;
            }
            return true;
        }
    }
}
