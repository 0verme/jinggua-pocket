#include "jinggua/palm/pocket.h"

namespace jinggua::palm {

void Blocks::toss(bool left, bool right) {
  if (done || count >= answers.size()) return;
  flat = {left, right};
  const Answer result = left != right ? Answer::Yes : left ? Answer::Smile : Answer::No;
  answers[count++] = result;
  done = count == 3 || (triple ? result != Answer::Yes : result != Answer::Smile);
}

void Blocks::reset() {
  const bool keepRule = triple;
  *this = Blocks{};
  triple = keepRule;
}

void Pocket::begin(PreferencesData initial) {
  settings_ = initial;
  domain::HistoryRecord item;
  for (std::size_t i = 0; i < history_.count(); ++i) {
    if (history_.get(i, item)) {
      settings_.collect(item.originalNumber);
      settings_.collect(item.changedNumber);
    }
  }
}

bool Pocket::canShake() const {
  return (phase_ == Phase::Moving || phase_ == Phase::Ready) &&
         (page_ == Page::Coins || (page_ == Page::Blocks && !blocks_.done));
}

void Pocket::enter(Phase phase, uint32_t now) {
  phase_ = phase;
  started_ = now;
}

void Pocket::gesture(bool shaking, bool landed, uint32_t now) {
  if (!canShake()) return;
  if (phase_ == Phase::Moving) {
    if (landed) launch(now);
    else if (!shaking) enter(Phase::Ready, now);
  } else if (shaking) {
    enter(Phase::Moving, now);
  }
}

void Pocket::launch(uint32_t now) {
  if (isBlock()) {
    // Draw faces in a specified order, independent of argument evaluation order.
    const bool left = random_.tossCoin() == domain::CoinSide::Front;
    const bool right = random_.tossCoin() == domain::CoinSide::Front;
    blocks_.toss(left, right);
  } else if (!session_.castLine()) {
    automatic_ = false;
    enter(Phase::Ready, now);
    return;
  }
  enter(Phase::Falling, now);
}

void Pocket::finish(uint32_t now) {
  enter(Phase::Showing, now);
  if (isBlock() || !session_.isComplete()) return;
  const auto item = domain::makeHistoryRecord(*session_.result());
  if (item) {
    current_ = *item;
    saved_ = history_.add(current_);
    album_ = current_.originalNumber;
    settings_.collect(album_);
    settings_.collect(current_.changedNumber);
  }
}

void Pocket::tick(uint32_t now) {
  switch (phase_) {
    case Phase::Rolling:
      if (elapsed(now) >= (automatic_ ? 335U : 580U)) launch(now);
      break;
    case Phase::Falling:
      if (elapsed(now) >= fallMs()) finish(now);
      break;
    case Phase::Showing:
      if (elapsed(now) < (!isBlock() && session_.isComplete() ? 760U : 320U)) break;
      if (!isBlock() && session_.isComplete()) {
        automatic_ = false;
        page_ = Page::Card;
      }
      enter(automatic_ ? Phase::Rolling : Phase::Ready, now);
      break;
    default: break;
  }
}

uint8_t Pocket::visibleLines() const {
  auto n = session_.lineCount();
  if (!isBlock() && phase_ == Phase::Falling && n) --n;
  return static_cast<uint8_t>(n);
}

bool Pocket::face(unsigned i) const {
  if (isBlock()) return i < 2 && blocks_.flat[i];
  const auto* line = session_.latestLine();
  return line ? (i < 3 && line->coins.coins[i] == domain::CoinSide::Front) : i < 2;
}

const domain::HistoryRecord& Pocket::record() const {
  if (page_ == Page::History || page_ == Page::Past || page_ == Page::PastCode)
    return past_;
  return current_;
}

void Pocket::readHistory(std::size_t index) {
  historyIndex_ = index;
  past_ = {};
  const auto n = history_.count();
  if (index < n && !history_.get(n - 1 - index, past_)) past_ = {};
}

void Pocket::resume() {
  page_ = isBlock() ? Page::Blocks : session_.isComplete() ? Page::Card : Page::Coins;
}

void Pocket::restart() {
  if (isBlock()) blocks_.reset();
  else {
    session_.reset();
    current_ = {};
    saved_ = true;
  }
  resume();
}

void Pocket::choose() {
  switch (choice_) {
    case Choice::Resume: resume(); break;
    case Choice::Reset:
      if (isBlock() ? (blocks_.count && !blocks_.done)
                    : (session_.lineCount() && !session_.isComplete()))
        page_ = Page::Confirm;
      else restart();
      break;
    case Choice::Gallery: page_ = Page::Gallery; break;
    case Choice::History:
      readHistory(0);
      page_ = Page::History;
      break;
    case Choice::Theme:
      settings_.light = !settings_.light;
      break;
    case Choice::Sound:
      settings_.sound = !settings_.sound;
      break;
    case Choice::Switch:
      mode_ = isBlock() ? Page::Coins : Page::Blocks;
      resume();
      break;
    case Choice::Rule:
      if (!ruleLocked()) {
        blocks_.triple = !blocks_.triple;
        mode_ = Page::Blocks;
        resume();
      }
      break;
    default: break;
  }
}

void Pocket::input(application::InputEvent event, uint32_t now) {
  using E = application::InputEvent;
  if (busy() || event == E::None || event == E::Shake || flipped_) return;
  const bool a = event == E::PrimaryClick;
  const bool hold = event == E::PrimaryLongPress;
  const bool b = event == E::SecondaryClick;
  if (event == E::LongPress) {
    if (page_ == Page::Menu) page_ = beforeMenu_;
    else {
      beforeMenu_ = page_ == Page::Confirm ? mode_ : page_;
      choice_ = Choice::Resume;
      page_ = Page::Menu;
    }
    return;
  }
  switch (page_) {
    case Page::Menu:
      if (b) choice_ = static_cast<Choice>((static_cast<int>(choice_) + 1) %
                                            static_cast<int>(Choice::Count));
      if (a) choose();
      break;
    case Page::Confirm:
      if (b) resume();
      if (a) restart();
      break;
    case Page::Coins:
    case Page::Blocks:
      if (b) {
        mode_ = isBlock() ? Page::Coins : Page::Blocks;
        resume();
      } else if (isBlock() && hold) {
        if (!ruleLocked()) blocks_.triple = !blocks_.triple;
      } else if (isBlock() && blocks_.done) {
        if (a) restart();
      } else if (a || hold) {
        automatic_ = hold;
        enter(Phase::Rolling, now);
      }
      break;
    case Page::Card:
    case Page::Details:
    case Page::Code:
      if (hold && page_ != Page::Code && current_.changedNumber) flipped_ = true;
      if (a) page_ = page_ == Page::Card ? Page::Details : Page::Card;
      if (b) page_ = page_ == Page::Code ? Page::Card : Page::Code;
      break;
    case Page::Gallery:
      if (hold) settings_.light = !settings_.light;
      else album_ = static_cast<uint8_t>((album_ + (a ? 0 : 62)) % 64 + 1);
      break;
    case Page::History:
      if (!history_.count()) { resume(); break; }
      if (a) readHistory((historyIndex_ + 1) % history_.count());
      if (b && past_.originalNumber) page_ = Page::Past;
      if (hold && past_.changedNumber) flipped_ = true;
      break;
    case Page::Past:
    case Page::PastCode:
      if (hold && page_ == Page::Past && past_.changedNumber) flipped_ = true;
      if (a) page_ = Page::History;
      if (b) page_ = page_ == Page::Past ? Page::PastCode : Page::Past;
      break;
  }
}

}  // namespace jinggua::palm
