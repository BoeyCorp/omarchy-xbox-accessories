<svg xmlns="http://www.w3.org/2000/svg" width="512" height="512" viewBox="0 0 512 512">
  <title>Xbox Accessories</title>
  <desc>An Xbox Elite controller seen from the front: a bold shell in the theme's main gradient with a hard shadow, crisp cutout controls, a faceted d-pad disc, and Elite profile LEDs.</desc>
  <defs>
    <linearGradient id="main" x1="0" y1="0" x2="1" y2="1">
      <stop stop-color="{{ icon_main }}"/>
      <stop offset="1" stop-color="{{ icon_main_end }}"/>
    </linearGradient>
    <path id="shell" d="M256 124 C294 122 324 112 356 112 C388 112 418 118 440 132 C474 152 486 182 490 222 C496 286 498 364 456 392 C430 410 402 402 390 374 C376 344 358 318 332 314 C304 308 280 306 256 306 C232 306 208 308 180 314 C154 318 136 344 122 374 C110 402 82 410 56 392 C14 364 16 286 22 222 C26 182 38 152 72 132 C94 118 124 112 156 112 C188 112 218 122 256 124 Z"/>
  </defs>
  <!-- Bumpers peeking along the top edge. -->
  <path d="M108 118 Q154 96 196 112 L192 128 L104 134 Z" fill="{{ icon_main_end }}" opacity=".85"/>
  <path d="M404 118 Q358 96 316 112 L320 128 L408 134 Z" fill="{{ icon_main_end }}" opacity=".85"/>
  <!-- Controller body in the theme's main gradient with a hard drop shadow. -->
  <use href="#shell" fill="{{ icon_shadow }}" transform="translate(0 12)"/>
  <use href="#shell" fill="url(#main)"/>
  <!-- Guide button orb. -->
  <circle cx="256" cy="164" r="25" fill="{{ icon_body }}"/>
  <path d="M242 152 Q256 163 270 152 M243 177 Q256 165 269 177" fill="none" stroke="url(#main)" stroke-width="5.5" stroke-linecap="round"/>
  <!-- Left thumbstick. -->
  <circle cx="144" cy="204" r="36" fill="{{ icon_body }}"/>
  <circle cx="144" cy="204" r="20" fill="{{ icon_edge }}"/>
  <!-- Right thumbstick. -->
  <circle cx="316" cy="264" r="36" fill="{{ icon_body }}"/>
  <circle cx="316" cy="264" r="20" fill="{{ icon_edge }}"/>
  <!-- Elite faceted d-pad disc. -->
  <circle cx="196" cy="266" r="31" fill="{{ icon_body }}"/>
  <path d="M196 242 V290 M172 266 H220" stroke="url(#main)" stroke-width="7" stroke-linecap="round"/>
  <!-- Profile indicator LEDs (Elite Series 2 signature). -->
  <rect x="249" y="250" width="14" height="5" rx="2.5" fill="{{ icon_paper }}"/>
  <rect x="249" y="261" width="14" height="5" rx="2.5" fill="{{ icon_body }}" opacity=".85"/>
  <rect x="249" y="272" width="14" height="5" rx="2.5" fill="{{ icon_body }}" opacity=".6"/>
  <!-- View & Menu buttons. -->
  <circle cx="222" cy="206" r="9" fill="{{ icon_body }}"/>
  <circle cx="290" cy="206" r="9" fill="{{ icon_body }}"/>
  <!-- ABXY face buttons. -->
  <circle cx="374" cy="166" r="16" fill="{{ icon_body }}"/>
  <circle cx="340" cy="200" r="16" fill="{{ icon_body }}"/>
  <circle cx="408" cy="200" r="16" fill="{{ icon_mark }}"/>
  <circle cx="374" cy="234" r="16" fill="{{ icon_paper }}"/>
</svg>
