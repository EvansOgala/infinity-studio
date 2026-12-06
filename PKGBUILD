pkgname=infinity-studio-git
pkgver=0.r0.g0000000
pkgrel=1
pkgdesc="Qt desktop app for managing Infinity Linux ISO profiles"
arch=('x86_64')
url="https://github.com/EvansOgala/infinity-studio"
license=('GPL-3.0-only')
depends=('gcc-libs' 'git' 'qt6-base')
makedepends=('cmake' 'ninja')
optdepends=(
  'polkit: authenticate ISO builds with administrator privileges'
  'polkit-gnome: graphical PolicyKit authentication agent'
)
provides=('infinity-studio')
conflicts=('infinity-studio')
source=("git+https://github.com/EvansOgala/infinity-studio.git")
sha256sums=('SKIP')

pkgver() {
  cd "$srcdir/infinity-studio"
  printf '0.r%s.g%s' "$(git rev-list --count HEAD)" "$(git rev-parse --short HEAD)"
}

build() {
  cmake -S "$srcdir/infinity-studio" \
    -B "$srcdir/infinity-studio/build" \
    -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr
  cmake --build "$srcdir/infinity-studio/build" --parallel
}

package() {
  DESTDIR="$pkgdir" cmake --install "$srcdir/infinity-studio/build"
  install -Dm644 "$srcdir/infinity-studio/LICENSE" \
    "$pkgdir/usr/share/licenses/$pkgname/LICENSE"
}
