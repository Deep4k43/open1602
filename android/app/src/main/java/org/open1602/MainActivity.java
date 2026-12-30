// SPDX-License-Identifier: GPL-3.0-or-later
package org.open1602;

import android.app.AlertDialog;
import android.graphics.Color;
import android.graphics.drawable.GradientDrawable;
import android.os.Build;
import android.os.Bundle;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.WindowInsets;
import android.widget.Button;
import android.widget.HorizontalScrollView;
import android.widget.LinearLayout;
import android.widget.RelativeLayout;
import android.widget.TextView;

import org.libsdl.app.SDLActivity;

public class MainActivity extends SDLActivity {
    // Values shared with android_controls.cpp. Commands run on the SDL thread.
    private static final int TOOLBAR = 0x8001;
    private static native void gameAction(int action);
    private LinearLayout row;
    private HorizontalScrollView strip;

    @Override
    protected String[] getArguments() {
        return new String[] {"--no-intro", "--game-dir", getIntent().getStringExtra("gameDir")};
    }

    private int dp(int n) {
        return Math.round(n * getResources().getDisplayMetrics().density);
    }

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (mLayout == null || mSurface == null) return;
        mLayout.setBackgroundColor(0xff0b202a);
        strip = new HorizontalScrollView(this);
        strip.setFillViewport(true);
        strip.setHorizontalScrollBarEnabled(false);
        row = new LinearLayout(this);
        row.setGravity(Gravity.CENTER);
        strip.addView(row);
        RelativeLayout.LayoutParams bar = new RelativeLayout.LayoutParams(-1, dp(52));
        bar.addRule(RelativeLayout.ALIGN_PARENT_BOTTOM);
        mLayout.addView(strip, bar);
        // Reserve real space for the controls. SDL receives the new surface size
        // and translates touches relative to that surface, including on rotation.
        mSurface.setLayoutParams(new RelativeLayout.LayoutParams(-1, -1));
        layoutGame(null);
        mLayout.setOnApplyWindowInsetsListener((view, insets) -> {
            layoutGame(insets);
            return insets;
        });
        mLayout.requestApplyInsets();
        toolbar(0);
    }

    private void layoutGame(WindowInsets insets) {
        int left = dp(16), right = left, top = dp(8), bottom = dp(8);
        if (insets != null) {
            if (Build.VERSION.SDK_INT >= 30) {
                android.graphics.Insets safe = insets.getInsets(WindowInsets.Type.systemGestures()
                        | WindowInsets.Type.displayCutout() | WindowInsets.Type.systemBars());
                left = Math.max(left, safe.left);
                right = Math.max(right, safe.right);
                top = Math.max(top, safe.top);
                bottom = Math.max(bottom, safe.bottom);
            } else {
                left = Math.max(left, insets.getSystemWindowInsetLeft());
                right = Math.max(right, insets.getSystemWindowInsetRight());
                top = Math.max(top, insets.getSystemWindowInsetTop());
                bottom = Math.max(bottom, insets.getSystemWindowInsetBottom());
            }
        }
        mLayout.setPadding(left, top, right, bottom);
        RelativeLayout.LayoutParams surface = (RelativeLayout.LayoutParams) mSurface.getLayoutParams();
        if (surface.bottomMargin != dp(52)) {
            surface.bottomMargin = dp(52);
            mSurface.setLayoutParams(surface);
        }
    }

    private void button(String label, boolean primary, Runnable action) {
        Button b = new Button(this);
        b.setAllCaps(false);
        b.setText(label);
        b.setTextSize(14);
        b.setMinWidth(dp(48));
        b.setMinimumWidth(dp(48));
        b.setPadding(dp(10), 0, dp(10), 0);
        b.setSingleLine();
        b.setTextColor(primary ? 0xff102b35 : Color.WHITE);
        GradientDrawable shape = new GradientDrawable();
        shape.setCornerRadius(dp(9));
        shape.setColor(primary ? 0xffffd491 : 0xff214452);
        b.setBackground(new android.graphics.drawable.RippleDrawable(
                android.content.res.ColorStateList.valueOf(0x55ffffff), shape, null));
        b.setOnClickListener(v -> action.run());
        LinearLayout.LayoutParams size = new LinearLayout.LayoutParams(-2, dp(48));
        size.setMargins(dp(2), 0, dp(2), 0);
        row.addView(b, size);
    }

    private void key(String label, int code) {
        button(label, false, () -> {
            onNativeKeyDown(code);
            onNativeKeyUp(code);
        });
    }

    private void toolbar(int mode) {
        row.removeAllViews();
        if (mode == 0) {
            TextView hint = new TextView(this);
            hint.setText("Tap to choose   •   Swipe lists to scroll");
            hint.setTextColor(0xffc1dbdf);
            hint.setPadding(dp(12), 0, dp(12), 0);
            row.addView(hint);
        } else {
            if (mode == 2) {
                button("Place", true, () -> gameAction(4));
                button("Rotate", false, () -> gameAction(5));
            }
            key(mode == 2 ? "Cancel" : "Back", KeyEvent.KEYCODE_ESCAPE);
            button("Build", mode == 1, () -> gameAction(0));
            button("House", false, () -> gameAction(1));
            button("Road", false, () -> gameAction(2));
            button("Market", false, () -> gameAction(3));
            if (mode == 1) {
                key("Pause", KeyEvent.KEYCODE_F3);
                key("Menu", KeyEvent.KEYCODE_F10);
            }
        }
        button("Help", false, this::guide);
        if (mode == 0) key("Back", KeyEvent.KEYCODE_ESCAPE);
        strip.scrollTo(0, 0);
    }

    private void guide() {
        new AlertDialog.Builder(this).setTitle("Your first settlement")
            .setMessage("1. If you start with a ship, tap it. Hold and release on the sea to sail near a suitable shore. Use the warehouse (Kontor) button in the ship panel and place it on the coast. Unload wood and tools.\n\n"
                + "2. Choose House. Tap clear land inside your settlement to preview. Tap elsewhere to adjust, or drag the map under the preview. Tap Place to confirm. Check the status text for missing resources or blocked ground.\n\n"
                + "3. Add a Market and connect homes to it with roads. For a road, hold the starting tile for half a second, drag and release.\n\n"
                + "Build opens the full panel. Pinch to zoom, swipe the toolbar for more buttons, and use Back to leave a tool. Help does not pause the game.")
            .setPositiveButton("Got it", null).show();
    }

    @Override
    protected boolean onUnhandledMessage(int command, Object param) {
        if (command == TOOLBAR && row != null) {
            toolbar((Integer) param);
            return true;
        }
        return super.onUnhandledMessage(command, param);
    }
}
