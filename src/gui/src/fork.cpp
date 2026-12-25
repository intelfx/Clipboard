/*  The Clipboard Project - Cut, copy, and paste anything, anytime, anywhere, all from the terminal.
    Copyright (C) 2023 Jackson Huff and other contributors on GitHub.com
    SPDX-License-Identifier: GPL-3.0-or-later
    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.*/
#include <clipboard/fork.hpp>

#include <cerrno>
#include <initializer_list>
#include <utility>

#if defined(HAVE_FORK)
#include <fcntl.h>
#endif

void Forker::atFork(Forker::callback_t&& callback) {
    m_forkCallbacks.emplace_back(std::move(callback));
}

void Forker::atNonFork(Forker::callback_t&& callback) {
    m_nonForkCallbacks.emplace_back(std::move(callback));
}

#if defined(HAVE_FORK)
static int handshakeRead = -1;
static int handshakeWrite = -1;

static void closeHandshake(int& fd) {
    if (fd != -1) close(std::exchange(fd, -1));
}

void ForkHandshake::open() {
    int fds[2];
    if (pipe(fds) == -1) throw SimpleException("Error creating pipe");
    handshakeRead = fds[0];
    handshakeWrite = fds[1];
}

void ForkHandshake::enterParent() {
    closeHandshake(handshakeWrite);
}

void ForkHandshake::enterChild() {
    closeHandshake(handshakeRead);
}

void detachProcess() {
    setsid();
    for (auto sig : {SIGINT, SIGTERM, SIGQUIT})
        signal(sig, SIG_DFL);
    [[maybe_unused]] auto result = chdir("/");
    auto nullFd = open("/dev/null", O_RDWR);
    if (nullFd == -1) return;
    for (auto fd : {STDIN_FILENO, STDOUT_FILENO, STDERR_FILENO})
        dup2(nullFd, fd);
    if (nullFd > STDERR_FILENO) close(nullFd);
}

void sendSuccessSignal() {
    if (handshakeWrite == -1) return;
    detachProcess();
    [[maybe_unused]] auto result = write(handshakeWrite, "", 1);
    closeHandshake(handshakeWrite);
}

bool waitForSuccessSignal() {
    char byte;
    ssize_t result;
    do
        result = read(handshakeRead, &byte, 1);
    while (result == -1 && errno == EINTR);
    closeHandshake(handshakeRead);
    return result == 1;
}
#endif
