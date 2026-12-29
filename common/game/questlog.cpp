#include "questlog.h"
#include "serialize.h"
#include "gothic.h"

#include <algorithm>

QuestLog::QuestLog() {
  }

QuestLog::Quest &QuestLog::add(std::string_view name, Section s) {
  if(auto m = find(name))
    return *m;
  Quest q;
  q.name    = name;
  q.section = s;
  quests.emplace_back(q);
  return quests.back();
  }

void QuestLog::removeNotes(std::string_view prefix) {
  std::erase_if(quests,[prefix](const Quest& q) { return q.section==Note && std::string_view(q.name).starts_with(prefix); });
  }

void QuestLog::setStatus(std::string_view name, QuestLog::Status s) {
  auto m = find(name);
  if(m==nullptr && s==Status::Obsolete)
    return;
  auto& q  = add(name,Mission);
  if(s==Status::Success && q.status!=s)
    Gothic::inst().autosaveSoon();
  q.status = s;
  }

int QuestLog::status(std::string_view name) const {
  for(auto& q:quests)
    if(q.name==name)
      return int(q.status);
  return -1;
  }

void QuestLog::addEntry(std::string_view name, std::string_view entry, gtime time) {
  if(auto m = find(name)) {
    m->stamp.resize(m->entry.size());
    m->entry.emplace_back(entry);
    m->stamp.push_back({++lastNumber,time});
    m->activity = lastNumber;
    if(!isUnread(name))
      unread.emplace_back(name);
    // "OrderedLogs" (Ninja patch by szapp): the topic with the newest entry is listed first
    if(Gothic::settingsGetI("PATCHES","orderedLog")!=0)
      moveToTop(name);
    }
  }

bool QuestLog::isUnread(std::string_view name) const {
  return std::find(unread.begin(),unread.end(),name)!=unread.end();
  }

void QuestLog::markRead(std::string_view name) const {
  std::erase_if(unread,[&](const std::string& s){ return s==name; });
  }

void QuestLog::moveToTop(std::string_view name) {
  for(size_t i=0; i<quests.size(); ++i)
    if(quests[i].name==name) {
      // without a number yet (no entry recorded) the place in the list says it all
      if(quests[i].activity!=0 && quests[i].activity!=lastNumber)
        quests[i].activity = ++lastNumber;
      std::rotate(quests.begin()+ptrdiff_t(i),quests.begin()+ptrdiff_t(i)+1,quests.end());
      return;
      }
  }

QuestLog::Quest *QuestLog::find(std::string_view name) {
  for(auto& i:quests)
    if(i.name==name)
      return &i;
  return nullptr;
  }

void QuestLog::save(Serialize &fout) {
  uint32_t sz=uint32_t(quests.size());
  fout.write(sz);
  for(auto& i:quests){
    fout.write(i.name,uint8_t(i.section),uint8_t(i.status),i.entry);
    }
  }

void QuestLog::load(Serialize &fin) {
  uint32_t sz=0;
  fin.read(sz);
  quests.resize(sz);
  unread.clear();
  lastNumber = 0;

  for(auto& i:quests){
    i.stamp.clear();
    i.activity = 0;
    fin.read(i.name,reinterpret_cast<uint8_t&>(i.section),reinterpret_cast<uint8_t&>(i.status),i.entry);
    }
  }

void QuestLog::saveTimes(Serialize &fout) const {
  fout.write(lastNumber,uint32_t(quests.size()));
  for(auto& q:quests) {
    const uint32_t n = uint32_t(std::min(q.stamp.size(),q.entry.size()));
    fout.write(q.name,q.activity,n);
    for(uint32_t i=0; i<n; ++i)
      fout.write(q.stamp[i].number,q.stamp[i].time);
    }
  }

void QuestLog::loadTimes(Serialize &fin) {
  uint32_t count = 0;
  fin.read(lastNumber,count);
  for(uint32_t r=0; r<count; ++r) {
    std::string name;
    uint32_t    activity = 0, n = 0;
    fin.read(name,activity,n);
    Quest* q = find(name);
    for(uint32_t i=0; i<n; ++i) {
      Stamp s;
      fin.read(s.number,s.time);
      if(q!=nullptr && i<q->entry.size())
        q->stamp.push_back(s);
      }
    if(q!=nullptr)
      q->activity = activity;
    }
  }

bool QuestLog::isMarked(std::string_view name) const {
  return std::find(marked.begin(),marked.end(),name)!=marked.end();
  }

void QuestLog::toggleMark(std::string_view name) const {
  auto it = std::find(marked.begin(),marked.end(),name);
  if(it==marked.end())
    marked.emplace_back(name); else
    marked.erase(it);
  }

static void saveNames(Serialize &fout, const std::vector<std::string>& list) {
  fout.write(uint32_t(list.size()));
  for(auto& i:list)
    fout.write(i);
  }

static void loadNames(Serialize &fin, std::vector<std::string>& list) {
  uint32_t n = 0;
  fin.read(n);
  list.clear();
  for(uint32_t i=0; i<n && i<1024; ++i) {
    std::string name;
    fin.read(name);
    list.push_back(std::move(name));
    }
  }

void QuestLog::saveMarks(Serialize &fout) const    { saveNames(fout,marked);   }
void QuestLog::loadMarks(Serialize &fin)           { loadNames(fin, marked);   }
void QuestLog::saveGathered(Serialize &fout) const { saveNames(fout,gathered); }
void QuestLog::loadGathered(Serialize &fin)        { loadNames(fin, gathered); }

bool QuestLog::isGathered(std::string_view name) const {
  return std::find(gathered.begin(),gathered.end(),name)!=gathered.end();
  }

void QuestLog::setGathered(std::string_view name) const {
  if(!isGathered(name))
    gathered.emplace_back(name);
  }
