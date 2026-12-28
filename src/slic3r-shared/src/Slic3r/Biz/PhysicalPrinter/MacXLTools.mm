#import <AppKit/AppKit.h>

#include "Slic3r/Biz/PhysicalPrinter/XLTools.hpp"

namespace Slic3r::Biz::XLTools {
namespace {

NSString* text(const std::string& value)
{
    return [NSString stringWithUTF8String:value.c_str()] ?: @"";
}

NSAlert* panel(NSString* title, NSString* details, NSString* accept)
{
    auto* a = [NSAlert new];
    a.messageText = title;
    a.informativeText = details;
    [a addButtonWithTitle:accept];
    [a addButtonWithTitle:@"Annuler"].keyEquivalent = @"\033";
    return a;
}

NSView* form(NSAlert* a, NSUInteger rows)
{
    auto* v = [[NSView alloc] initWithFrame:NSMakeRect(0, 0, 420, 36 * rows)];
    a.accessoryView = v;
    return v;
}

void row(NSView* v, NSUInteger index, NSString* title, NSControl* input)
{
    const CGFloat y = NSHeight(v.frame) - 36 * (index + 1);
    auto* label = [NSTextField labelWithString:title];
    label.frame = NSMakeRect(0, y + 6, 148, 21);
    input.frame = NSMakeRect(148, y + 4, 272, 26);
    [input setAccessibilityLabel:title];
    [v addSubview:label];
    [v addSubview:input];
}

NSPopUpButton* tools(const std::vector<Head>& heads)
{
    auto* menu = [[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
    for (const auto& head : heads) {
        auto* title = [NSString stringWithFormat:@"T%u   %@  %@", head.number,
                       text(head.material), text(head.color)];
        [menu addItemWithTitle:title];
        menu.lastItem.tag = head.number;
        menu.lastItem.toolTip = title;
        if (head.color.size() == 7 && head.color[0] == '#') {
            unsigned rgb = 0;
            if ([[NSScanner scannerWithString:[text(head.color) substringFromIndex:1]] scanHexInt:&rgb]) {
                NSColor* color = [NSColor colorWithSRGBRed:((rgb >> 16) & 255) / 255.
                    green:((rgb >> 8) & 255) / 255. blue:(rgb & 255) / 255. alpha:1.];
                menu.lastItem.image = [NSImage imageWithSize:NSMakeSize(16, 16) flipped:NO
                    drawingHandler:^BOOL(NSRect rect) {
                        auto* dot = [NSBezierPath bezierPathWithOvalInRect:NSInsetRect(rect, 1, 1)];
                        [color setFill]; [dot fill];
                        [[NSColor separatorColor] setStroke]; [dot stroke];
                        return YES;
                    }];
            }
        }
    }
    return menu;
}

NSTextField* field(double initial)
{
    return [NSTextField textFieldWithString:[NSString stringWithFormat:@"%g", initial]];
}

double read_number(NSTextField* input)
{
    NSString* value = [input.stringValue stringByReplacingOccurrencesOfString:@"," withString:@"."];
    NSScanner* parser = [NSScanner scannerWithString:value];
    double n = 0;
    return [parser scanDouble:&n] && parser.isAtEnd && std::isfinite(n) ? n : -1.;
}

} // namespace

void message(const std::string& title, const std::string& detail)
{
    auto* a = [NSAlert new];
    a.messageText = text(title);
    a.informativeText = text(detail);
    [a addButtonWithTitle:@"OK"];
    [a runModal];
}

std::optional<Assignment> choose_assignment(const std::vector<Head>& heads, const Scene& scene)
{
    @autoreleasepool {
        if (![NSThread isMainThread] || heads.empty())
            return {};
        NSMutableString* info = [NSMutableString stringWithFormat:
            @"Têtes chargées sur la XL+  ·  %zu sur 5\nLes filaments et les couleurs seront actualisés pour tout le groupe d’impression.", heads.size()];
        if (scene.overrides)
            [info appendString:@"\nLes peintures et les réglages par pièce ou hauteur restent prioritaires."];
        if (scene.shared)
            [info appendString:@"\nToutes les instances d’un même objet partagent son réglage."];
        if (!scene.missing.empty())
            [info appendString:@"\nCertaines têtes utilisées sont vides. Choisissez leur remplacement pour tout le groupe, y compris les autres plateaux et les couleurs peintes."];
        auto* a = panel(@"Synchroniser les filaments XL+", info, @"Appliquer");
        auto* v = form(a, 2 + scene.missing.size());
        auto* target = [[NSPopUpButton alloc] initWithFrame:NSZeroRect pullsDown:NO];
        const auto add = [&](NSString* title, Scope scope) {
            [target addItemWithTitle:title];
            target.lastItem.tag = static_cast<NSInteger>(scope);
        };
        if (!scene.selection.empty())
            add([NSString stringWithFormat:@"Sélection (%zu objets)", scene.selection.size()], Scope::Selection);
        if (!scene.plate.empty())
            add([NSString stringWithFormat:@"Plateau actif (%zu objets)", scene.plate.size()], Scope::Plate);
        if (scene.plate.empty())
            add(@"Plateau vide", Scope::Keep);
        [target selectItemAtIndex:0];
        target.enabled = target.numberOfItems > 1;
        auto* head = tools(heads);
        [head insertItemWithTitle:@"Garder les affectations" atIndex:0];
        [head itemAtIndex:0].tag = 0;
        [head selectItemAtIndex:0];
        head.enabled = !scene.plate.empty();
        row(v, 0, @"Tête de base", head);
        row(v, 1, @"Appliquer à", target);
        NSMutableArray<NSPopUpButton*>* substitutes = [NSMutableArray array];
        for (auto from : scene.missing) {
            auto* menu = tools(heads);
            [menu insertItemWithTitle:scene.plate.empty() ? @"Choisir une tête" : @"Même tête que ci-dessus" atIndex:0];
            [menu itemAtIndex:0].tag = 0;
            [menu selectItemAtIndex:0];
            row(v, 2 + substitutes.count, [NSString stringWithFormat:@"Remplacer T%u par", from], menu);
            [substitutes addObject:menu];
        }
        while ([a runModal] == NSAlertFirstButtonReturn) {
            Assignment pick;
            pick.head = static_cast<unsigned>(head.selectedItem.tag);
            pick.scope = pick.head ? static_cast<Scope>(target.selectedItem.tag) : Scope::Keep;
            for (size_t i = 0; i < scene.missing.size(); ++i) {
                const auto to = static_cast<unsigned>(substitutes[i].selectedItem.tag);
                pick.replacements.at(scene.missing[i] - 1) = to ? to : pick.head;
            }
            if (accepts(pick, heads, scene))
                return pick;
            a.informativeText = @"Choisissez une tête chargée pour chaque tête vide à remplacer.";
        }
        return {};
    }
}

std::optional<Calibration> choose_calibration(const std::vector<Head>& heads)
{
    @autoreleasepool {
        if (![NSThread isMainThread] || heads.empty())
            return {};
        auto* a = panel(@"Débit volumétrique maximal",
            @"Choisissez la tête et son filament. La tour s’ouvre dans un projet séparé. Après impression, revenez dans cet onglet pour enregistrer le dernier palier entièrement réussi.",
            @"Préparer la tour");
        [a addButtonWithTitle:@"Saisir la mesure…"];
        auto* menu = tools(heads);
        [menu selectItemAtIndex:0];
        row(form(a, 1), 0, @"Tête active", menu);
        const auto action = [a runModal];
        if (action != NSAlertFirstButtonReturn && action != NSAlertThirdButtonReturn)
            return {};
        const auto& head = heads.at(menu.indexOfSelectedItem);
        Calibration answer{head.number};
        auto* title = [NSString stringWithFormat:@"T%u · %@", head.number, text(head.material)];
        if (action == NSAlertThirdButtonReturn) {
            auto* save = panel(title,
                @"Saisissez le dernier débit sans manque de matière, trou ni perte d’adhérence. Si la première bande est défectueuse, recommencez plus bas. Une copie distincte sera créée pour cette tête.",
                @"Calculer");
            auto* formView = form(save, 2);
            auto* good = [NSTextField textFieldWithString:@""];
            good.placeholderString = @"Dernier palier propre";
            auto* margin = field(10);
            row(formView, 0, @"Débit (mm³/s)", good);
            row(formView, 1, @"Marge (%)", margin);
            while ([save runModal] == NSAlertFirstButtonReturn) {
                answer.result = safe_limit(read_number(good), read_number(margin));
                if (!answer.result) {
                    save.informativeText = @"Entrez un débit de 1 à 30 mm³/s et une marge de 5 à 25 %.";
                    continue;
                }
                auto* confirm = panel(@"Enregistrer une copie", [NSString stringWithFormat:
                    @"%@\n\nDébit mesuré   %g mm³/s\nMarge   %g %%\nLimite de la copie   %.1f mm³/s\n\nSeule cette tête recevra la copie. Le profil d’origine restera disponible.",
                    title, read_number(good), read_number(margin), *answer.result], @"Créer la copie");
                if ([confirm runModal] == NSAlertFirstButtonReturn)
                    return answer;
            }
            return {};
        }

        const double current = head.limit > 0 ? std::min(head.limit, 25.) : 8.;
        const double step = current >= 15 ? 1. : current >= 7 ? .5 : .2;
        auto* setup = panel(title, [NSString stringWithFormat:
            @"Limite actuelle   %g mm³/s\nBuse 0,4 HF · couches 0,20 mm · socle 1 mm · bandes de 2 mm. Vérifiez la température du filament et surveillez l’essai. Arrêtez dès que l’extrusion devient irrégulière.",
            head.limit], @"Vérifier");
        auto* v = form(setup, 3);
        auto* start = field(std::max(1., std::floor(current - 6 * step)));
        auto* increment = field(step);
        auto* count = field(11);
        row(v, 0, @"Départ (mm³/s)", start);
        row(v, 1, @"Pas (mm³/s)", increment);
        row(v, 2, @"Nombre de paliers", count);
        while ([setup runModal] == NSAlertFirstButtonReturn) {
            double n = read_number(count);
            answer.ramp = {read_number(start), read_number(increment),
                           n >= 2 && n <= 20 && n == std::floor(n) ? static_cast<unsigned>(n) : 0u};
            const auto& r = answer.ramp;
            if (!r.valid()) {
                setup.informativeText = @"Choisissez 2 à 20 paliers, un pas de 0,1 à 3 mm³/s et une plage comprise entre 1 et 30 mm³/s.";
                continue;
            }
            NSMutableString* bands = [NSMutableString stringWithFormat:
                @"%@\nDébit visé sur les grandes lignes · hauteur depuis le plateau\n", title];
            for (unsigned i = 0; i < r.count; ++i)
                [bands appendFormat:@"\n%g – %g mm     →     %g mm³/s", Ramp::base + Ramp::band * i, Ramp::base + Ramp::band * (i + 1), r.rate(i)];
            [bands appendString:@"\n\nLa tour seule utilise une limite temporaire et un refroidissement adapté. Contrôlez le débit dans l’aperçu après tranchage. Aucune impression automatique."];
            if ([panel(@"Tour de calibration", bands, @"Créer le projet") runModal] == NSAlertFirstButtonReturn)
                return answer;
        }
        return {};
    }
}
} // namespace Slic3r::Biz::XLTools
