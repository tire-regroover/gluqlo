# Gluqlo Fling Physics - Android Device Testing Guide

## Overview

This guide provides manual test procedures to validate fling physics on actual Android devices or emulators. The tests compare gluqlo's menu fling behavior to native Android scrolling.

## Prerequisites

- Android device or emulator with gluqlo APK installed
- Calm environment (minimize background processes)
- Display refresh rate known (usually 60Hz, may be 120Hz)

## Test Procedures

### Test 1: Velocity Calculation - Slow Swipe

**Objective:** Verify that slow finger gestures produce proportional fling velocity.

**Procedure:**
1. Open gluqlo and open the menu
2. **Slowly** drag the menu list downward about 2-3 cm over ~1 second
3. Release the finger
4. Observe the list continuation

**Expected Behavior:**
- List should coast gently and stop within ~200-300ms
- Coasting distance should be short (~20-50 pixels)
- Motion should feel smooth and predictable

**Pass Criteria:**
- ✓ Fling velocity proportional to swipe speed
- ✓ No sudden acceleration or jerky motion
- ✓ Stops smoothly without bouncing

**Compare to Native:**
- Swipe slowly in browser's scroll view or system app
- Gluqlo behavior should match (minus any bounce)

---

### Test 2: Velocity Calculation - Medium Swipe

**Objective:** Validate accurate velocity calculation at typical swipe speeds.

**Procedure:**
1. Open menu in gluqlo
2. **Normally** drag the list downward about 5 cm over ~0.5 seconds (medium speed)
3. Release quickly
4. Time how long the list continues to scroll before stopping
5. Estimate the fling distance

**Expected Behavior:**
- Fling should continue for ~400-600ms (theoretical: 500ms)
- Coasting distance should be ~200-300 pixels
- Smooth linear deceleration (not exponential)

**Pass Criteria:**
- ✓ Fling continues for approximately 0.5 seconds
- ✓ Smooth deceleration (velocity decreases linearly)
- ✓ No overshoot or bounce
- ✓ Stopping is abrupt (not easing)

**Measurement Tips:**
- Use a stopwatch to time fling duration
- Try multiple swipes and average results
- Fast medium swipes: ~400ms, Slow medium swipes: ~600ms

**Compare to Native:**
- Perform same gesture in browser scrolling or system list
- Timing should be very similar (within 50-100ms)
- Deceleration curve should feel nearly identical

---

### Test 3: Velocity Calculation - Fast Swipe

**Objective:** Test high-speed fling and velocity capping.

**Procedure:**
1. Open menu in gluqlo
2. **Quickly** drag the list downward 8-10 cm over ~0.3-0.4 seconds (fast swipe)
3. Release with snapping motion
4. Observe and time the fling
5. Estimate total distance traveled

**Expected Behavior:**
- Fling should continue for ~800ms-1000ms (theoretical: 1000ms for 2000px/s)
- Coasting distance should be ~400-600 pixels
- If device allows super-fast swipes, velocity should cap at 8000 px/s

**Pass Criteria:**
- ✓ Fling continues for ~1 second
- ✓ Distance is substantial (~500 pixels)
- ✓ Deceleration is linear and consistent
- ✓ No velocity spike or jerk at start of fling
- ✓ Super-fast swipes don't cause extreme fling

**Edge Case: Velocity Cap**
- Attempt a very aggressive, flick-down gesture
- Fling should not exceed ~1-1.5 seconds of coasting
- If velocity uncapped, fling would continue >>2 seconds

**Compare to Native:**
- Fast scroll in browser or app
- Gluqlo timing should match closely
- Native Android may have slightly longer decay if using spring physics

---

### Test 4: Deceleration Consistency - Multiple Swipes

**Objective:** Verify that deceleration is uniform and frame-rate independent.

**Procedure:**
1. Open menu in gluqlo
2. Perform 5 identical medium-speed swipes:
   - Each swipe: same speed, same distance, same release technique
   - Time each fling duration
   - Estimate distance for each
3. Record results

**Expected Results:**
- All flings should have nearly identical duration (±20ms)
- All flings should travel similar distances (±10%)
- Deceleration curve should be identical each time
- Timing should not vary by swipe number (no memory/heat effects)

**Pass Criteria:**
- ✓ Timing consistency: std dev < 20ms across 5 trials
- ✓ Distance consistency: std dev < 5%
- ✓ No "first swipe" anomalies
- ✓ No thermal throttling (consistent performance after 20+ swipes)

**Data Collection Example:**
```
Swipe | Duration | Distance | Notes
  1   | 495ms    | 245px    | -
  2   | 502ms    | 251px    | -
  3   | 498ms    | 248px    | -
  4   | 500ms    | 250px    | -
  5   | 503ms    | 252px    | -
  
Avg:  | 499.6ms  | 249.2px  |
Std:  | ±3.4ms   | ±2.4px   | ✓ PASS
```

**Thermal Test (Optional):**
- Perform 50+ rapid swipes in succession
- Measure first 5 and last 5 flings
- Results should remain consistent

---

### Test 5: Edge Clamping - Boundary Stopping

**Objective:** Verify that list stops cleanly at edges without bounce.

**Procedure:**
1. Open menu in gluqlo
2. Navigate to the **top of the list** (can't scroll up further)
3. Fling **upward** (swipe down) with medium speed
4. Observe what happens when list hits top boundary
5. Repeat at **bottom of the list**, fling downward (swipe up)

**Expected Behavior:**
- When fling reaches boundary:
  - List stops **immediately** (not gradually)
  - No bounce or spring-back
  - No overshoot beyond edge
  - Velocity becomes zero (no residual motion)

**Pass Criteria:**
- ✓ Fling stops exactly at boundary (top or bottom)
- ✓ No visible bounce/overshoot
- ✓ Stopping is clean and instant
- ✓ Menu remains in final position (doesn't drift back)

**Failure Indicators:**
- ✗ List bounces away from edge
- ✗ List overshoots and snaps back
- ✗ List slowly drifts after edge collision
- ✗ List can scroll beyond edge (broken clamping)

**Compare to Native:**
- Many Android apps bounce on edge (intentional design)
- Gluqlo's clamping (no bounce) is **different** but correct
- Compare to system list that uses edge clamping (not all do)
- Compare to browser scroll: varies by browser/app

---

### Test 6: Pause Before Release - Zero Velocity

**Objective:** Ensure that pausing before releasing produces minimal fling.

**Procedure:**
1. Open menu in gluqlo
2. **Drag list downward** quickly over ~0.3 seconds
3. **Stop dragging** (keep finger stationary on screen) for ~0.5 seconds
4. **Release finger**
5. Observe if list continues scrolling

**Expected Behavior:**
- After pausing for 0.5 seconds, velocity should be nearly zero
- Fling should be minimal or non-existent (~20-50ms of coasting)
- List should not jump or snap

**Pass Criteria:**
- ✓ Pausing produces near-zero fling velocity
- ✓ No "phantom fling" after pause
- ✓ No jerk or acceleration when releasing
- ✓ Smooth, natural behavior

**Failure Indicators:**
- ✗ List continues fling even after long pause
- ✗ Fling velocity doesn't decrease with pause time
- ✗ Sudden motion when releasing after pause

**Why This Matters:**
- Users expect pausing to cancel fling
- Improves control and predictability
- Prevents accidental flings

---

### Test 7: Fling Interruption - Catching a Moving List

**Objective:** Verify that touching a fling-in-progress stops it cleanly.

**Procedure:**
1. Open menu in gluqlo
2. Fling the list (medium speed swipe and release)
3. **While the list is still coasting** (after ~200ms), touch the list
4. Hold finger still for ~200ms
5. Release finger
6. Observe behavior

**Expected Behavior:**
- When you touch the coasting list:
  - Fling **stops immediately**
  - List does not "rubber band" or resume
- When you release (after holding still):
  - List should remain stationary
  - No automatic re-fling should occur

**Pass Criteria:**
- ✓ Fling stops instantly upon touch
- ✓ No overshoot when stopping
- ✓ No automatic re-fling after release
- ✓ List behaves as if newly touched (can re-fling naturally)

**Failure Indicators:**
- ✗ Fling continues despite touch
- ✗ List overshoots or bounces when stopped
- ✗ List unexpectedly re-flings
- ✗ Touch input is ignored during fling

---

### Test 8: Comparison to Native Android Scrolling

**Objective:** Conduct subjective comparison with native Android scrolling.

**Side-by-Side Comparison:**
1. Open gluqlo menu (menu system using fling physics)
2. Open a native Android app with a scrollable list (e.g., Settings, Gmail, Contacts)
3. Perform the **same swipe gesture** in both:
   - **Slow swipe:** ~1 second, short distance
   - **Medium swipe:** ~0.5 seconds, medium distance
   - **Fast swipe:** ~0.3 seconds, long distance
4. Compare **feel** and **duration**

**What to Compare:**

| Aspect | Gluqlo | Native Android | Match? |
|--------|--------|-----------------|--------|
| Slow fling duration | ~200-300ms | ~200-300ms | ✓ |
| Medium fling duration | ~450-550ms | ~450-550ms | ✓ |
| Fast fling duration | ~900-1100ms | ~900-1100ms | ✓ |
| Deceleration curve | Linear | Exponential* | ⚠ |
| Edge behavior | Clamp | Bounce | ✗ |
| Feel | Responsive | Responsive | ~ |

*Note: Native Android ListView uses exponential decay; Gluqlo uses constant deceleration. Both are valid, different designs.

**Expected Findings:**
- ✓ Timing should be very similar
- ✓ Starting velocity should feel comparable
- ⚠ Deceleration curve may feel slightly different (linear vs exponential)
- ✓ Overall responsiveness should feel similar
- ✗ Edge behavior will be different (intentional design choice)

**Device Variables:**
- Display refresh rate affects perceived smoothness
- Touch latency affects feel
- System load can cause frame drops
- Processor thermal state might affect frame rate consistency

---

## Detailed Measurements

### Timing Measurement Setup

**What You'll Need:**
- Stopwatch or phone timer (1ms accuracy not required)
- Video camera (optional, for precise frame-by-frame analysis)

**Method 1: Manual Stopwatch**
1. Fling the list
2. Start stopwatch when finger releases
3. Stop stopwatch when list visibly stops moving
4. Record time to nearest 100ms

**Method 2: Video Frame Analysis** (more accurate)
1. Film the fling at 60fps (most phones default)
2. Count frames from release to stop
3. Time = frame_count / 60 seconds
4. Example: 30 frames = 500ms

**Method 3: Reference Comparison**
1. Fling in native Android app first (time it)
2. Fling in gluqlo with same gesture
3. Compare visual stopping points and timing

---

## Troubleshooting

### Fling seems too slow or stops too quickly

**Possible Causes:**
1. ❌ Touch input latency is high (>50ms) - check device responsiveness
2. ❌ System overload - close background apps
3. ❌ Display refresh rate too low - check device settings
4. ⚠ Deceleration parameter adjusted (should be 2000 px/s²)

**How to Check:**
- Compare to same gesture in native app
- If native is fast and gluqlo is slow → device issue
- If both are slow → normal for device
- If only gluqlo is slow → code issue (unlikely, test validates it)

### Fling seems too fast or continues too long

**Possible Causes:**
1. ❌ Velocity capping not working
2. ⚠ Touch being misinterpreted (high sensitivity)
3. ⚠ Faster display refresh rate expected (120Hz device?)

**How to Check:**
- Perform extreme flick gesture
- Fling should cap and not exceed ~1.5 seconds
- Compare to native app behavior

### List bounces at edges (unexpected)

**Expected vs Actual:**
- **Expected:** Gluqlo clamps (no bounce)
- **Actual:** Seeing bounce

**Possible Causes:**
1. Different version of gluqlo (verify you have latest)
2. System-level gesture override (unlikely)
3. Misinterpretation of motion (not bounce, but settling?)

**What to Check:**
- Confirm list position is clamped (doesn't exceed boundary)
- Release finger and wait 500ms - should not drift
- Scroll manually past edge - should stop hard at boundary

---

## Test Results Template

```
Device: ________________
OS: ________________
Display: ____________ Hz
Test Date: ________________

TEST 1: Slow Swipe
Duration: ______ ms
Distance: ______ px
Result: ✓ PASS / ⚠ MARGINAL / ✗ FAIL
Notes: _________________________________

TEST 2: Medium Swipe
Duration: ______ ms
Distance: ______ px
Result: ✓ PASS / ⚠ MARGINAL / ✗ FAIL
Notes: _________________________________

TEST 3: Fast Swipe
Duration: ______ ms
Distance: ______ px
Result: ✓ PASS / ⚠ MARGINAL / ✗ FAIL
Notes: _________________________________

TEST 4: Consistency (5 swipes)
Avg Duration: ______ ms (±______ ms)
Avg Distance: ______ px (±______ %)
Result: ✓ PASS / ⚠ MARGINAL / ✗ FAIL
Notes: _________________________________

TEST 5: Edge Clamping
Top boundary: ✓ PASS / ✗ FAIL
Bottom boundary: ✓ PASS / ✗ FAIL
Bounce observed? YES / NO
Result: ✓ PASS / ⚠ MARGINAL / ✗ FAIL
Notes: _________________________________

TEST 6: Pause Before Release
Fling after pause: ✓ Minimal / ⚠ Moderate / ✗ Full
Result: ✓ PASS / ⚠ MARGINAL / ✗ FAIL
Notes: _________________________________

TEST 7: Fling Interruption
Stops on touch? ✓ YES / ✗ NO
Resumes after? ✓ NO / ✗ YES
Result: ✓ PASS / ⚠ MARGINAL / ✗ FAIL
Notes: _________________________________

TEST 8: Native Comparison
Similar timing? ✓ YES / ⚠ CLOSE / ✗ NO
Similar feel? ✓ YES / ⚠ CLOSE / ✗ NO
Result: ✓ PASS / ⚠ MARGINAL / ✗ FAIL
Notes: _________________________________

OVERALL RESULT: ✓ PASS / ⚠ MARGINAL / ✗ FAIL
Issues Found: _________________________________
Recommendations: _________________________________
```

## Summary

The gluqlo fling physics implementation should:

1. ✓ Produce velocity proportional to swipe speed
2. ✓ Use constant 2000 px/s² deceleration
3. ✓ Stop at reasonable times (0.25-1.0 seconds typical)
4. ✓ Clamp at list edges without bounce
5. ✓ Respect pause-before-release (zero fling)
6. ✓ Allow interruption with touch
7. ✓ Feel smooth and responsive
8. ✓ Closely match native Android scrolling (except edge behavior)

If all tests pass with these criteria, the fling physics are working correctly and match Android platform conventions.
