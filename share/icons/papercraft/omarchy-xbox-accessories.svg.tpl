<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512" viewBox="0 0 512 512">
  <title>Xbox Accessories</title>
  <desc>An Xbox Elite Wireless Controller Series 2 seen from the front, matching the real controller silhouette in the theme's main gradient with a hard shadow and crisp controls.</desc>
  <defs>
    <linearGradient id="main" x1="0" y1="0" x2="1" y2="1">
      <stop stop-color="{{ icon_main }}"/>
      <stop offset="1" stop-color="{{ icon_main_end }}"/>
    </linearGradient>
    <!-- Traced directly from the real Xbox Elite Series 2 front silhouette. -->
    <path id="shell" d="M 192 102 L 320 102 C 330 102 336 92 346 92 C 362 92 396 104 414 117 C 420 122 422 132 431 141 C 446 156 462 195 478 260 C 488 302 492 332 490 356 C 488 380 474 402 454 414 C 446 419 440 420 434 416 C 414 401 384 366 364 344 C 354 333 346 329 332 329 L 180 329 C 166 329 158 333 148 344 C 128 366 98 401 78 416 C 72 420 66 419 58 414 C 38 402 24 380 22 356 C 20 332 24 302 34 260 C 50 195 66 156 81 141 C 90 132 92 122 98 117 C 116 104 150 92 166 92 C 176 92 182 102 192 102 Z"/>
  </defs>
  <!-- Controller body in the theme's main gradient with a hard drop shadow. -->
  <use href="#shell" fill="{{ icon_shadow }}" transform="translate(0 12)"/>
  <use href="#shell" fill="url(#main)"/>
  <!-- Guide button orb. -->
  <circle cx="256" cy="136" r="21" fill="{{ icon_body }}"/>
  <path d="M244 126 Q256 135 268 126 M245 147 Q256 137 267 147" fill="none" stroke="url(#main)" stroke-width="4.8" stroke-linecap="round"/>
  <!-- Left thumbstick. -->
  <circle cx="134" cy="182" r="34" fill="{{ icon_body }}"/>
  <circle cx="134" cy="182" r="19" fill="{{ icon_edge }}"/>
  <!-- Right thumbstick. -->
  <circle cx="320" cy="257" r="34" fill="{{ icon_body }}"/>
  <circle cx="320" cy="257" r="19" fill="{{ icon_edge }}"/>
  <!-- Elite faceted d-pad disc. -->
  <circle cx="194" cy="261" r="33" fill="{{ icon_body }}"/>
  <path d="M194 236 V286 M169 261 H219" stroke="url(#main)" stroke-width="7" stroke-linecap="round"/>
  <!-- View, Menu & Profile button. -->
  <circle cx="222" cy="184" r="9" fill="{{ icon_body }}"/>
  <circle cx="291" cy="184" r="9" fill="{{ icon_body }}"/>
  <rect x="247" y="205" width="18" height="8" rx="4" fill="{{ icon_body }}"/>
  <!-- Profile indicator LEDs (Elite Series 2 signature). -->
  <rect x="249" y="248" width="14" height="5" rx="2.5" fill="{{ icon_paper }}"/>
  <rect x="249" y="259" width="14" height="5" rx="2.5" fill="{{ icon_body }}" opacity=".85"/>
  <rect x="249" y="270" width="14" height="5" rx="2.5" fill="{{ icon_body }}" opacity=".6"/>
  <!-- ABXY face buttons. -->
  <circle cx="379" cy="154" r="15" fill="{{ icon_body }}"/>
  <circle cx="347" cy="184" r="15" fill="{{ icon_body }}"/>
  <circle cx="411" cy="184" r="15" fill="{{ icon_mark }}"/>
  <circle cx="379" cy="216" r="15" fill="{{ icon_paper }}"/>
</svg>
