#pragma once
void webStart();
void webLoop();
bool webWifiChanged();
bool webUpdating();      // a firmware upload is in progress   // true once after the user saved new Wi-Fi credentials
bool webAuthOk();            // settings-page password check (true when none is set); asks the browser for it otherwise
