#ifndef RGB2DVI_DETECT_H
#define RGB2DVI_DETECT_H

// Main loop: reacts to sync events. On a lock, picks the profile by the
// source's fingerprint (auto on); on loss, blanks.
void detect_poll(void);

#endif
